#include "dm_eglantine.h"

#include <arpa/inet.h>
#include <assert.h>
#include <enet/enet.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zstd.h>

enum {
    ID_JOIN_REQUEST = 1,
    ID_JOIN_SUCCESS = 2,
    ID_ROOM_INFORMATION = 3,
    ID_SET_GAME_INFO = 4,
    ID_PROXY_PACKET = 5,
    ID_LDN_PACKET = 6,
    ID_NAME_COLLISION = 8,
};

typedef struct {
    uint8_t data[1 << 16];
    size_t size;
} builder;

typedef struct {
    ENetHost *host;
    ENetPeer *peer;
    atomic_int running;
    atomic_int got_ldn;
    atomic_int got_proxy;
    atomic_int join_attempts;
} server_state;

typedef struct {
    atomic_int state;
    atomic_int ldn;
    atomic_int proxy;
} client_state;

static void put(builder *b, const void *data, size_t size) {
    assert(b->size + size <= sizeof b->data);
    memcpy(b->data + b->size, data, size);
    b->size += size;
}

static void put_u8(builder *b, uint8_t value) { put(b, &value, sizeof value); }

static void put_u16(builder *b, uint16_t value) {
    value = htons(value);
    put(b, &value, sizeof value);
}

static void put_u32(builder *b, uint32_t value) {
    value = htonl(value);
    put(b, &value, sizeof value);
}

static void put_ip(builder *b, uint32_t ip) {
    uint8_t bytes[4] = {
        (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip,
    };
    put(b, bytes, sizeof bytes);
}

static void put_blob(builder *b, const void *data, size_t size) {
    put_u32(b, (uint32_t)size);
    put(b, data, size);
}

static int read_u32(const uint8_t **cursor, const uint8_t *end, uint32_t *value) {
    if (*cursor + 4 > end) return 0;
    uint32_t wire;
    memcpy(&wire, *cursor, sizeof wire);
    *cursor += 4;
    *value = ntohl(wire);
    return 1;
}

static int read_blob(const uint8_t **cursor, const uint8_t *end,
                     const uint8_t **data, size_t *size) {
    uint32_t length;
    if (!read_u32(cursor, end, &length) || *cursor + length > end) return 0;
    *data = *cursor;
    *size = length;
    *cursor += length;
    return 1;
}

static int read_string(const uint8_t **cursor, const uint8_t *end,
                       const uint8_t **data, size_t *size) {
    return read_blob(cursor, end, data, size);
}

static void send_builder(ENetPeer *peer, builder *b) {
    ENetPacket *packet = enet_packet_create(b->data, b->size, ENET_PACKET_FLAG_RELIABLE);
    assert(packet);
    assert(enet_peer_send(peer, 0, packet) == 0);
}

static void send_join_success(ENetPeer *peer) {
    builder b = {0};
    put_u8(&b, ID_JOIN_SUCCESS);
    put_ip(&b, 0xc0a80102u);
    send_builder(peer, &b);
}

static void send_ldn(ENetPeer *peer) {
    const uint8_t payload[] = {0x32, 0xab, 0x98, 0x64};
    builder b = {0};
    put_u8(&b, ID_LDN_PACKET);
    put_u8(&b, 3);
    put_ip(&b, 0xc0a80101u);
    put_ip(&b, 0xc0a80102u);
    put_u8(&b, 1);
    put_blob(&b, payload, sizeof payload);
    send_builder(peer, &b);
}

static void send_proxy_one(ENetPeer *peer, const void *payload, size_t payload_size, int use_zstd) {
    uint8_t encoded[256];
    const void *wire = payload;
    size_t size = payload_size;
    if (use_zstd) {
        size = ZSTD_compress(encoded, sizeof encoded, payload, payload_size, 3);
        assert(!ZSTD_isError(size));
        wire = encoded;
    }
    builder b = {0};
    put_u8(&b, ID_PROXY_PACKET);
    put_u8(&b, 1);
    put_ip(&b, 0xc0a80102u);
    put_u16(&b, 49152);
    put_u8(&b, 1);
    put_ip(&b, 0xc0a80101u);
    put_u16(&b, 49152);
    put_u8(&b, 4);
    put_u8(&b, 0);
    put_blob(&b, wire, size);
    send_builder(peer, &b);
}

static void send_proxy(ENetPeer *peer) {
    send_proxy_one(peer, "eglantine-proxy", sizeof "eglantine-proxy", 0);
    send_proxy_one(peer, "legacy-proxy", sizeof "legacy-proxy", 1);
}

static void check_join(const uint8_t *data, size_t size, const char *nickname) {
    const uint8_t *cursor = data + 1, *end = data + size, *blob;
    size_t blob_size;
    assert(read_string(&cursor, end, &blob, &blob_size));
    assert(blob_size == strlen(nickname) && !memcmp(blob, nickname, blob_size));
    assert(cursor + 4 <= end && !memcmp(cursor, "\xff\xff\xff\xff", 4));
    cursor += 4;
    uint32_t version;
    assert(read_u32(&cursor, end, &version) && version == 1);
    assert(read_string(&cursor, end, &blob, &blob_size));
    assert(blob_size == 8 && !memcmp(blob, "password", 8));
    assert(read_string(&cursor, end, &blob, &blob_size));
    assert(blob_size == 5 && !memcmp(blob, "token", 5));
    assert(cursor == end);
}

static void check_ldn(const uint8_t *data, size_t size, server_state *state) {
    assert(size > 1 && data[1] == 0);
    atomic_store(&state->got_ldn, 1);
}

static void check_proxy(const uint8_t *data, size_t size, server_state *state) {
    const uint8_t *cursor = data + 1, *end = data + size, *payload;
    size_t payload_size;
    assert(cursor + 1 + 4 + 2 + 1 + 4 + 2 + 1 + 1 <= end);
    cursor += 1 + 4 + 2 + 1 + 4 + 2 + 1 + 1;
    assert(read_blob(&cursor, end, &payload, &payload_size));
    uint8_t decoded[64];
    size_t content_size = ZSTD_getFrameContentSize(payload, payload_size);
    assert(content_size != ZSTD_CONTENTSIZE_ERROR &&
           content_size != ZSTD_CONTENTSIZE_UNKNOWN &&
           content_size <= sizeof decoded);
    size_t decoded_size = ZSTD_decompress(decoded, sizeof decoded, payload, payload_size);
    assert(!ZSTD_isError(decoded_size));
    assert(decoded_size == 4 && !memcmp(decoded, "ping", 4));
    atomic_store(&state->got_proxy, 1);
}

static void *server_main(void *argument) {
    server_state *state = argument;
    while (atomic_load(&state->running)) {
        ENetEvent event;
        int result = enet_host_service(state->host, &event, 20);
        if (result <= 0) continue;
        if (event.type == ENET_EVENT_TYPE_CONNECT) {
            state->peer = event.peer;
            builder info = {0};
            put_u8(&info, ID_ROOM_INFORMATION);
            send_builder(state->peer, &info);
            enet_host_flush(state->host);
        } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            const uint8_t *data = event.packet->data;
            size_t size = event.packet->dataLength;
            assert(size > 0);
            switch (data[0]) {
            case ID_JOIN_REQUEST: {
                int attempt = atomic_fetch_add(&state->join_attempts, 1) + 1;
                check_join(data, size, attempt == 1 ? "Test" : "Test-2");
                if (attempt == 1) {
                    builder collision = {0};
                    put_u8(&collision, ID_NAME_COLLISION);
                    send_builder(state->peer, &collision);
                    enet_host_flush(state->host);
                    break;
                }
                send_join_success(state->peer);
                send_ldn(state->peer);
                send_proxy(state->peer);
                enet_host_flush(state->host);
                break;
            }
            case ID_LDN_PACKET:
                check_ldn(data, size, state);
                break;
            case ID_PROXY_PACKET:
                check_proxy(data, size, state);
                break;
            }
            enet_packet_destroy(event.packet);
        } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
            state->peer = NULL;
        }
    }
    return NULL;
}

static void state_changed(void *opaque, int state) {
    atomic_store(&((client_state *)opaque)->state, state);
}

static void ldn_received(void *opaque, uint8_t type, uint32_t local_ip, uint32_t remote_ip,
                         int broadcast, const uint8_t *data, size_t size) {
    (void)local_ip;
    (void)remote_ip;
    client_state *state = opaque;
    assert(type == 3 && broadcast && size == 4);
    assert(!memcmp(data, "\x32\xab\x98\x64", 4));
    atomic_store(&state->ldn, 1);
}

static void proxy_received(void *opaque, const dm_eglantine_endpoint *local,
                           const dm_eglantine_endpoint *remote, int broadcast,
                           const uint8_t *data, size_t size) {
    (void)broadcast;
    client_state *state = opaque;
    assert(local->port == 49152 && remote->port == 49152);
    if (size == sizeof "eglantine-proxy" && !memcmp(data, "eglantine-proxy", size))
        atomic_fetch_or(&state->proxy, 1);
    else if (size == sizeof "legacy-proxy" && !memcmp(data, "legacy-proxy", size))
        atomic_fetch_or(&state->proxy, 2);
}

int main(void) {
    extern int dm_launcher_probe_eglantine(const char *, unsigned, const char *, const char *,
                                           const char *, int *, char *, unsigned long);
    assert(enet_initialize() == 0);
    ENetAddress address = {.port = 0};
    assert(enet_address_set_host(&address, "127.0.0.1") == 0);
    server_state server = {0};
    server.host = enet_host_create(&address, 4, 1, 0, 0);
    assert(server.host);
    server.host->mtu = 1200;
    atomic_init(&server.running, 1);
    atomic_init(&server.join_attempts, 0);
    pthread_t thread;
    assert(pthread_create(&thread, NULL, server_main, &server) == 0);

    client_state client = {0};
    dm_eglantine_callbacks callbacks = {
        .state_changed = state_changed,
        .ldn_packet = ldn_received,
        .proxy_packet = proxy_received,
    };
    dm_eglantine *room = dm_eglantine_join("127.0.0.1", server.host->address.port, "Test",
                                           "password", "token", &callbacks, &client);
    assert(room);
    assert(dm_eglantine_wait_joined(room, 3000) == 0);
    assert(dm_eglantine_fake_ip(room) == 0xc0a80102u);

    assert(dm_eglantine_send_ldn(room, 0, 0xc0a80102u, 0, 1, NULL, 0) == 0);
    dm_eglantine_endpoint local = {
        .ip = 0xc0a80102u, .port = 49152, .family = 1, .protocol = 4,
    };
    dm_eglantine_endpoint remote = {
        .ip = 0xc0a80101u, .port = 49152, .family = 1, .protocol = 4,
    };
    assert(dm_eglantine_send_proxy(room, &local, &remote, 0, "ping", 4) == 0);

    for (int i = 0; i < 100 && (!atomic_load(&client.ldn) || atomic_load(&client.proxy) != 3 ||
                                !atomic_load(&server.got_ldn) || !atomic_load(&server.got_proxy)); i++)
        usleep(20000);
    assert(atomic_load(&client.ldn));
    assert(atomic_load(&client.proxy) == 3);
    assert(atomic_load(&server.got_ldn));
    assert(atomic_load(&server.got_proxy));
    assert(atomic_load(&client.state) == DM_EGLANTINE_JOINED);

    dm_eglantine_destroy(room);
    atomic_store(&server.join_attempts, 0);
    int probe_error = -1;
    char probe_message[256] = "";
    assert(dm_launcher_probe_eglantine("127.0.0.1", server.host->address.port, "Test",
                                       "password", "token", &probe_error, probe_message,
                                       sizeof probe_message) == 0);
    assert(probe_error == DM_EGLANTINE_ERROR_NONE);
    assert(strstr(probe_message, "192.168."));
    atomic_store(&server.running, 0);
    pthread_join(thread, NULL);
    enet_host_destroy(server.host);
    enet_deinitialize();
    puts("ok dm_eglantine");
    return 0;
}
