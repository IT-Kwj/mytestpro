#include "dm_eglantine.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <enet/enet.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <zstd.h>

enum {
    ID_JOIN_REQUEST = 1,
    ID_JOIN_SUCCESS = 2,
    ID_ROOM_INFORMATION = 3,
    ID_SET_GAME_INFO = 4,
    ID_PROXY_PACKET = 5,
    ID_LDN_PACKET = 6,
    ID_NAME_COLLISION = 8,
    ID_IP_COLLISION = 9,
    ID_VERSION_MISMATCH = 10,
    ID_WRONG_PASSWORD = 11,
    ID_CLOSE_ROOM = 12,
    ID_ROOM_IS_FULL = 13,
    ID_HOST_KICKED = 15,
    ID_HOST_BANNED = 16,
    ID_JOIN_SUCCESS_AS_MOD = 24,
};

enum {
    NETWORK_VERSION = 1,
    MAX_PACKET = 1 << 20,
};

typedef struct {
    uint8_t *data;
    size_t size;
    size_t read;
    int valid;
} packet;

typedef struct send_item {
    ENetPacket *packet;
    struct send_item *next;
} send_item;

struct dm_eglantine {
    pthread_mutex_t lock;
    pthread_cond_t condition;
    pthread_mutex_t send_lock;
    pthread_t worker;
    atomic_int running;
    atomic_int state;
    atomic_int error;
    ENetHost *client;
    ENetPeer *peer;
    uint32_t fake_ip;
    char *host;
    char *nickname;
    char joined_nickname[21];
    int nickname_attempt;
    char *password;
    char *token;
    send_item *send_head;
    send_item *send_tail;
    dm_eglantine_callbacks callbacks;
    void *opaque;
};

static pthread_once_t init_once = PTHREAD_ONCE_INIT;
static int init_result;

static void enet_init_once(void) {
    init_result = enet_initialize();
}

static void set_state(dm_eglantine *room, int state) {
    int previous = atomic_exchange(&room->state, state);
    if (previous == state) return;
    if (room->callbacks.state_changed) room->callbacks.state_changed(room->opaque, state);
    pthread_mutex_lock(&room->lock);
    pthread_cond_broadcast(&room->condition);
    pthread_mutex_unlock(&room->lock);
}

static void set_error(dm_eglantine *room, int error) {
    atomic_store(&room->error, error);
}

static void put_u8(packet *p, uint8_t value) {
    if (!p->valid || p->size + 1 > MAX_PACKET) {
        p->valid = 0;
        return;
    }
    p->data[p->size++] = value;
}

static void put_u16(packet *p, uint16_t value) {
    uint16_t wire = htons(value);
    if (!p->valid || p->size + sizeof wire > MAX_PACKET) {
        p->valid = 0;
        return;
    }
    memcpy(p->data + p->size, &wire, sizeof wire);
    p->size += sizeof wire;
}

static void put_u32(packet *p, uint32_t value) {
    uint32_t wire = htonl(value);
    if (!p->valid || p->size + sizeof wire > MAX_PACKET) {
        p->valid = 0;
        return;
    }
    memcpy(p->data + p->size, &wire, sizeof wire);
    p->size += sizeof wire;
}

static void put_bytes(packet *p, const void *data, size_t size) {
    if (!p->valid || p->size + size > MAX_PACKET) {
        p->valid = 0;
        return;
    }
    if (size) memcpy(p->data + p->size, data, size);
    p->size += size;
}

static void put_string(packet *p, const char *value) {
    size_t size = value ? strlen(value) : 0;
    if (size > UINT32_MAX) {
        p->valid = 0;
        return;
    }
    put_u32(p, (uint32_t)size);
    put_bytes(p, value, size);
}

static void put_ip(packet *p, uint32_t ip) {
    uint8_t bytes[4] = {
        (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip,
    };
    put_bytes(p, bytes, sizeof bytes);
}

static int get_bytes(packet *p, void *out, size_t size) {
    if (!p->valid || p->read + size > p->size) {
        p->valid = 0;
        return 0;
    }
    memcpy(out, p->data + p->read, size);
    p->read += size;
    return 1;
}

static int get_u8(packet *p, uint8_t *out) {
    return get_bytes(p, out, sizeof *out);
}

static int get_u16(packet *p, uint16_t *out) {
    uint16_t wire;
    if (!get_bytes(p, &wire, sizeof wire)) return 0;
    *out = ntohs(wire);
    return 1;
}

static int get_u32(packet *p, uint32_t *out) {
    uint32_t wire;
    if (!get_bytes(p, &wire, sizeof wire)) return 0;
    *out = ntohl(wire);
    return 1;
}

static int get_ip(packet *p, uint32_t *out) {
    uint8_t bytes[4];
    if (!get_bytes(p, bytes, sizeof bytes)) return 0;
    *out = ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) | bytes[3];
    return 1;
}

static int get_blob(packet *p, const uint8_t **out, size_t *size) {
    uint32_t length;
    if (!get_u32(p, &length) || p->read + length > p->size) {
        p->valid = 0;
        return 0;
    }
    *out = p->data + p->read;
    *size = length;
    p->read += length;
    return 1;
}

static int send_packet(dm_eglantine *room, packet *p) {
    if (!p->valid) return -1;
    ENetPacket *packet = enet_packet_create(p->data, p->size, ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return -1;
    send_item *item = calloc(1, sizeof(*item));
    if (!item) {
        enet_packet_destroy(packet);
        return -1;
    }
    item->packet = packet;
    pthread_mutex_lock(&room->send_lock);
    if (room->send_tail) room->send_tail->next = item;
    else room->send_head = item;
    room->send_tail = item;
    pthread_mutex_unlock(&room->send_lock);
    return 0;
}

static int send_join(dm_eglantine *room) {
    packet p = {.data = calloc(1, MAX_PACKET), .valid = 1};
    if (!p.data) return -1;
    put_u8(&p, ID_JOIN_REQUEST);
    put_string(&p, room->nickname_attempt ? room->joined_nickname : room->nickname);
    put_ip(&p, 0xffffffffu);  /* NoPreferredIP */
    put_u32(&p, NETWORK_VERSION);
    put_string(&p, room->password);
    put_string(&p, room->token);
    int result = send_packet(room, &p);
    free(p.data);
    return result;
}

static int send_game_info(dm_eglantine *room, const char *name, uint64_t id,
                          uint32_t version) {
    packet p = {.data = calloc(1, MAX_PACKET), .valid = 1};
    if (!p.data) return -1;
    put_u8(&p, ID_SET_GAME_INFO);
    put_string(&p, name);
    put_u32(&p, (uint32_t)(id >> 32));
    put_u32(&p, (uint32_t)id);
    put_u32(&p, version);
    int result = send_packet(room, &p);
    free(p.data);
    return result;
}

static int decompress_packet(const uint8_t *source, size_t source_size,
                             uint8_t **output, size_t *output_size) {
    unsigned long long size = ZSTD_getFrameContentSize(source, source_size);
    if (size == ZSTD_CONTENTSIZE_ERROR || size == ZSTD_CONTENTSIZE_UNKNOWN || size > MAX_PACKET)
        return -1;
    uint8_t *data = malloc(size ? (size_t)size : 1);
    if (!data) return -1;
    size_t got = ZSTD_decompress(data, (size_t)size, source, source_size);
    if (ZSTD_isError(got)) {
        free(data);
        return -1;
    }
    *output = data;
    *output_size = got;
    return 0;
}

static int compress_packet(const uint8_t *source, size_t source_size,
                           uint8_t **output, size_t *output_size) {
    if ((!source && source_size) || source_size > MAX_PACKET) return -1;
    size_t bound = ZSTD_compressBound(source_size);
    if (ZSTD_isError(bound) || bound > MAX_PACKET) return -1;
    uint8_t *data = malloc(bound ? bound : 1);
    if (!data) return -1;
    size_t got = ZSTD_compress(data, bound, source ? (const void *)source : "", source_size,
                               ZSTD_CLEVEL_DEFAULT);
    if (ZSTD_isError(got) || got > MAX_PACKET) {
        free(data);
        return -1;
    }
    *output = data;
    *output_size = got;
    return 0;
}

static void handle_ldn(dm_eglantine *room, packet *p) {
    uint8_t type;
    uint32_t local_ip, remote_ip;
    uint8_t broadcast;
    const uint8_t *data;
    size_t size;
    if (!get_u8(p, &type) || !get_ip(p, &local_ip) || !get_ip(p, &remote_ip) ||
        !get_u8(p, &broadcast) || !get_blob(p, &data, &size))
        return;
    if (room->callbacks.ldn_packet)
        room->callbacks.ldn_packet(room->opaque, type, local_ip, remote_ip, broadcast != 0, data, size);
}

static int read_endpoint(packet *p, dm_eglantine_endpoint *endpoint) {
    uint16_t port;
    if (!get_u8(p, &endpoint->family) || !get_ip(p, &endpoint->ip) || !get_u16(p, &port))
        return 0;
    endpoint->port = port;
    return 1;
}

static void handle_proxy(dm_eglantine *room, packet *p) {
    dm_eglantine_endpoint local = {0}, remote = {0};
    uint8_t broadcast;
    const uint8_t *payload;
    size_t payload_size, size = 0;
    uint8_t *legacy = NULL;
    if (!read_endpoint(p, &local) || !read_endpoint(p, &remote) ||
        !get_u8(p, &local.protocol) || !get_u8(p, &broadcast) ||
        !get_blob(p, &payload, &payload_size))
        return;
    remote.protocol = local.protocol;
    const uint8_t *data = payload;
    size = payload_size;
    // Lichii/Eglantine compress proxy payloads with zstd. Accept a raw payload
    // too so older switch2mac peers keep working.
    if (payload_size >= 4 && payload[0] == 0x28 && payload[1] == 0xb5 &&
        payload[2] == 0x2f && payload[3] == 0xfd &&
        decompress_packet(payload, payload_size, &legacy, &size) == 0) {
        data = legacy;
    }
    if (room->callbacks.proxy_packet)
        room->callbacks.proxy_packet(room->opaque, &local, &remote, broadcast != 0, data, size);
    free(legacy);
}

static void handle_packet(dm_eglantine *room, const uint8_t *data, size_t size) {
    packet p = {.data = (uint8_t *)data, .size = size, .valid = 1};
    uint8_t type;
    if (!get_u8(&p, &type)) return;
    switch (type) {
    case ID_ROOM_INFORMATION:
        if (atomic_load(&room->state) < DM_EGLANTINE_JOINED)
            set_state(room, DM_EGLANTINE_WAITING);
        break;
    case ID_JOIN_SUCCESS:
    case ID_JOIN_SUCCESS_AS_MOD: {
        uint32_t fake_ip;
        if (!get_ip(&p, &fake_ip)) {
            set_error(room, DM_EGLANTINE_ERROR_PROTOCOL);
            set_state(room, DM_EGLANTINE_ERROR);
            break;
        }
        pthread_mutex_lock(&room->lock);
        room->fake_ip = fake_ip;
        pthread_mutex_unlock(&room->lock);
        set_state(room, DM_EGLANTINE_JOINED);
        break;
    }
    case ID_PROXY_PACKET:
        handle_proxy(room, &p);
        break;
    case ID_LDN_PACKET:
        handle_ldn(room, &p);
        break;
    case ID_NAME_COLLISION:
        if (room->nickname_attempt < 98) {
            room->nickname_attempt++;
            snprintf(room->joined_nickname, sizeof(room->joined_nickname), "%.*s-%d",
                     room->nickname_attempt < 10 ? 18 : 17, room->nickname,
                     room->nickname_attempt + 1);
        } else {
            set_error(room, DM_EGLANTINE_ERROR_NAME_COLLISION);
            set_state(room, DM_EGLANTINE_ERROR);
            break;
        }
        set_state(room, DM_EGLANTINE_WAITING);
        if (send_join(room)) {
            set_error(room, DM_EGLANTINE_ERROR_CONNECT);
            set_state(room, DM_EGLANTINE_ERROR);
        }
        break;
    case ID_IP_COLLISION:
        set_error(room, DM_EGLANTINE_ERROR_IP_COLLISION);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_VERSION_MISMATCH:
        set_error(room, DM_EGLANTINE_ERROR_VERSION);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_WRONG_PASSWORD:
        set_error(room, DM_EGLANTINE_ERROR_PASSWORD);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_ROOM_IS_FULL:
        set_error(room, DM_EGLANTINE_ERROR_ROOM_FULL);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_HOST_KICKED:
        set_error(room, DM_EGLANTINE_ERROR_KICKED);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_HOST_BANNED:
        set_error(room, DM_EGLANTINE_ERROR_BANNED);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    case ID_CLOSE_ROOM:
        set_error(room, DM_EGLANTINE_ERROR_LOST);
        set_state(room, DM_EGLANTINE_ERROR);
        break;
    default:
        break;
    }
}

static void drain_sends(dm_eglantine *room) {
    pthread_mutex_lock(&room->send_lock);
    send_item *items = room->send_head;
    room->send_head = NULL;
    room->send_tail = NULL;
    pthread_mutex_unlock(&room->send_lock);
    while (items) {
        send_item *next = items->next;
        if (!room->peer || enet_peer_send(room->peer, 0, items->packet) < 0)
            enet_packet_destroy(items->packet);
        free(items);
        items = next;
    }
    if (room->client) enet_host_flush(room->client);
}

static void *worker_main(void *argument) {
    dm_eglantine *room = argument;
    pthread_setname_np("mkw-eglantine-room");
    while (atomic_load(&room->running)) {
        ENetEvent event;
        int result = enet_host_service(room->client, &event, 50);
        if (result < 0) {
            set_state(room, DM_EGLANTINE_ERROR);
            break;
        }
        if (result == 0) {
            drain_sends(room);
            continue;
        }
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            room->peer = event.peer;
            set_state(room, DM_EGLANTINE_WAITING);
            if (send_join(room)) {
                set_error(room, DM_EGLANTINE_ERROR_CONNECT);
                set_state(room, DM_EGLANTINE_ERROR);
            }
            break;
        case ENET_EVENT_TYPE_RECEIVE:
            handle_packet(room, event.packet->data, event.packet->dataLength);
            enet_packet_destroy(event.packet);
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            room->peer = NULL;
            if (atomic_load(&room->state) != DM_EGLANTINE_ERROR)
                set_error(room, DM_EGLANTINE_ERROR_LOST);
            set_state(room, DM_EGLANTINE_LOST);
            atomic_store(&room->running, 0);
            break;
        case ENET_EVENT_TYPE_NONE:
            break;
        }
        drain_sends(room);
    }
    drain_sends(room);
    if (room->peer) {
        enet_peer_disconnect(room->peer, 0);
        room->peer = NULL;
        enet_host_flush(room->client);
    }
    return NULL;
}

static char *copy_string(const char *value) {
    if (!value) return strdup("");
    return strdup(value);
}

static char *copy_nickname(const char *value) {
    if (!value || !*value) return strdup("IT_K");
    char safe[21];
    size_t length = 0;
    for (const unsigned char *cursor = (const unsigned char *)value; *cursor && length < 20; cursor++) {
        if (isalnum(*cursor) || *cursor == ' ' || *cursor == '.' || *cursor == '_' || *cursor == '-')
            safe[length++] = (char)*cursor;
        else
            return strdup("IT_K");
    }
    if (length < 4) return strdup("IT_K");
    safe[length] = '\0';
    return strdup(safe);
}

dm_eglantine *dm_eglantine_join(const char *host, uint16_t port, const char *nickname,
                                const char *password, const char *token,
                                const dm_eglantine_callbacks *callbacks, void *opaque) {
    if (!host || !*host || !port) return NULL;
    pthread_once(&init_once, enet_init_once);
    if (init_result) return NULL;
    dm_eglantine *room = calloc(1, sizeof(*room));
    if (!room) return NULL;
    pthread_mutex_init(&room->lock, NULL);
    pthread_cond_init(&room->condition, NULL);
    pthread_mutex_init(&room->send_lock, NULL);
    atomic_init(&room->running, 1);
    atomic_init(&room->state, DM_EGLANTINE_CONNECTING);
    atomic_init(&room->error, DM_EGLANTINE_ERROR_NONE);
    room->host = copy_string(host);
    room->nickname = copy_nickname(nickname);
    snprintf(room->joined_nickname, sizeof(room->joined_nickname), "%.20s", room->nickname);
    room->password = copy_string(password);
    room->token = copy_string(token);
    if (callbacks) room->callbacks = *callbacks;
    room->opaque = opaque;
    room->client = enet_host_create(NULL, 1, 1, 0, 0);
    if (!room->client) goto fail;
    room->client->mtu = 1200;
    ENetAddress address = {0};
    if (enet_address_set_host(&address, host)) goto fail;
    address.port = port;
    if (!enet_host_connect(room->client, &address, 1, 0)) goto fail;
    if (pthread_create(&room->worker, NULL, worker_main, room)) goto fail;
    return room;
fail:
    if (room->client) enet_host_destroy(room->client);
    free(room->host);
    free(room->nickname);
    free(room->password);
    free(room->token);
    pthread_mutex_destroy(&room->send_lock);
    pthread_cond_destroy(&room->condition);
    pthread_mutex_destroy(&room->lock);
    free(room);
    return NULL;
}

void dm_eglantine_destroy(dm_eglantine *room) {
    if (!room) return;
    atomic_store(&room->running, 0);
    pthread_join(room->worker, NULL);
    send_item *item = room->send_head;
    while (item) {
        send_item *next = item->next;
        enet_packet_destroy(item->packet);
        free(item);
        item = next;
    }
    if (room->client) enet_host_destroy(room->client);
    free(room->host);
    free(room->nickname);
    free(room->password);
    free(room->token);
    pthread_mutex_destroy(&room->send_lock);
    pthread_cond_destroy(&room->condition);
    pthread_mutex_destroy(&room->lock);
    free(room);
}

int dm_eglantine_wait_joined(dm_eglantine *room, int timeout_ms) {
    if (!room) return -1;
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += timeout_ms / 1000;
    deadline.tv_nsec += (long)(timeout_ms % 1000) * 1000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }
    pthread_mutex_lock(&room->lock);
    while (atomic_load(&room->state) < DM_EGLANTINE_JOINED) {
        int result = pthread_cond_timedwait(&room->condition, &room->lock, &deadline);
        if (result == ETIMEDOUT) break;
    }
    int state = atomic_load(&room->state);
    pthread_mutex_unlock(&room->lock);
    return state == DM_EGLANTINE_JOINED ? 0 : -1;
}

int dm_eglantine_state(dm_eglantine *room) {
    return room ? atomic_load(&room->state) : DM_EGLANTINE_IDLE;
}

int dm_eglantine_error(dm_eglantine *room) {
    return room ? atomic_load(&room->error) : DM_EGLANTINE_ERROR_CONNECT;
}

const char *dm_eglantine_error_message(dm_eglantine *room) {
    switch (dm_eglantine_error(room)) {
    case DM_EGLANTINE_ERROR_NONE: return "no error";
    case DM_EGLANTINE_ERROR_CONNECT: return "could not connect to the room";
    case DM_EGLANTINE_ERROR_NAME_COLLISION: return "the nickname is already in use";
    case DM_EGLANTINE_ERROR_IP_COLLISION: return "the virtual IP address is already in use";
    case DM_EGLANTINE_ERROR_VERSION: return "the room uses another Eglantine network version";
    case DM_EGLANTINE_ERROR_PASSWORD: return "the room password is wrong";
    case DM_EGLANTINE_ERROR_ROOM_FULL: return "the room is full";
    case DM_EGLANTINE_ERROR_LOST: return "the room connection was lost";
    case DM_EGLANTINE_ERROR_KICKED: return "the room host removed this player";
    case DM_EGLANTINE_ERROR_BANNED: return "the room host banned this player";
    case DM_EGLANTINE_ERROR_PROTOCOL: return "the room sent an invalid packet";
    default: return "unknown room error";
    }
}

const char *dm_eglantine_error_message_zh(int error) {
    switch (error) {
    case DM_EGLANTINE_ERROR_NONE: return "连接正常";
    case DM_EGLANTINE_ERROR_CONNECT: return "无法连接房间服务器，请检查 IP、端口和网络。";
    case DM_EGLANTINE_ERROR_NAME_COLLISION: return "昵称已被占用。";
    case DM_EGLANTINE_ERROR_IP_COLLISION: return "房间虚拟 IP 冲突。";
    case DM_EGLANTINE_ERROR_VERSION: return "Eglantine 房间协议版本不匹配。";
    case DM_EGLANTINE_ERROR_PASSWORD: return "房间密码错误。";
    case DM_EGLANTINE_ERROR_ROOM_FULL: return "房间人数已满。";
    case DM_EGLANTINE_ERROR_LOST: return "Eglantine 房间连接已断开。";
    case DM_EGLANTINE_ERROR_KICKED: return "你已被房间管理员移出。";
    case DM_EGLANTINE_ERROR_BANNED: return "你已被房间管理员封禁。";
    case DM_EGLANTINE_ERROR_PROTOCOL: return "房间返回了无法识别的数据。";
    default: return "Eglantine 房间连接失败。";
    }
}

int dm_eglantine_joined(dm_eglantine *room) {
    return dm_eglantine_state(room) == DM_EGLANTINE_JOINED;
}

uint32_t dm_eglantine_fake_ip(dm_eglantine *room) {
    if (!room) return 0;
    pthread_mutex_lock(&room->lock);
    uint32_t ip = room->fake_ip;
    pthread_mutex_unlock(&room->lock);
    return ip;
}

int dm_eglantine_set_game_info(dm_eglantine *room, const char *name, uint64_t id,
                               uint32_t version) {
    if (!dm_eglantine_joined(room)) return -1;
    return send_game_info(room, name, id, version);
}

int dm_eglantine_send_ldn(dm_eglantine *room, uint8_t type, uint32_t local_ip,
                          uint32_t remote_ip, int broadcast, const void *data, size_t size) {
    if (!dm_eglantine_joined(room) || size > UINT32_MAX) return -1;
    packet p = {.data = calloc(1, MAX_PACKET), .valid = 1};
    if (!p.data) return -1;
    put_u8(&p, ID_LDN_PACKET);
    put_u8(&p, type);
    put_ip(&p, local_ip);
    put_ip(&p, remote_ip);
    put_u8(&p, broadcast != 0);
    put_u32(&p, (uint32_t)size);
    put_bytes(&p, data, size);
    int result = send_packet(room, &p);
    free(p.data);
    return result;
}

int dm_eglantine_send_proxy(dm_eglantine *room, const dm_eglantine_endpoint *local,
                            const dm_eglantine_endpoint *remote, int broadcast,
                            const void *data, size_t size) {
    if (!dm_eglantine_joined(room) || !local || !remote || size > UINT32_MAX) return -1;
    uint8_t *compressed = NULL;
    size_t compressed_size = 0;
    if (compress_packet(data, size, &compressed, &compressed_size)) return -1;
    packet p = {.data = calloc(1, MAX_PACKET), .valid = 1};
    if (!p.data) {
        free(compressed);
        return -1;
    }
    put_u8(&p, ID_PROXY_PACKET);
    put_u8(&p, local->family);
    put_ip(&p, local->ip);
    put_u16(&p, local->port);
    put_u8(&p, remote->family);
    put_ip(&p, remote->ip);
    put_u16(&p, remote->port);
    put_u8(&p, local->protocol);
    put_u8(&p, broadcast != 0);
    put_u32(&p, (uint32_t)compressed_size);
    put_bytes(&p, compressed, compressed_size);
    int result = send_packet(room, &p);
    free(compressed);
    free(p.data);
    return result;
}
