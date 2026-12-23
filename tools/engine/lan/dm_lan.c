#include "dm_lan.h"
#include "dm_eglantine.h"
#include "dm_lan_config.h"
#ifndef DM_LAN_AUTH_STUB
#include "dm_lan_auth.h"
#endif

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

enum {
    LDN_PORT = 11452,
    LDN_NODES = 8,
    LDN_ADVERTISE_MAX = 384,
    LDN_SCAN_MAX = 16,
    LDN_PACKET_MAX = 2048,
};

enum {
    LDN_PACKET_SCAN,
    LDN_PACKET_SCAN_RESPONSE,
    LDN_PACKET_CONNECT,
    LDN_PACKET_SYNC,
    LDN_PACKET_DISCONNECT,
    LDN_PACKET_DESTROY,
};

#define LDN_MAGIC 0x11451400u

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;
    uint8_t type;
    uint8_t compressed;
    uint16_t length;
    uint16_t decompressed_length;
    uint8_t reserved[2];
} ldn_header;

typedef struct {
    uint8_t raw[6];
} ldn_mac;

typedef struct {
    uint8_t length;
    char raw[33];
} ldn_ssid;

typedef struct {
    ldn_mac bssid;
    ldn_ssid ssid;
    int16_t channel;
    int8_t link_level;
    uint8_t network_type;
    uint32_t unknown;
} ldn_common;

typedef struct {
    uint32_t ipv4;
    ldn_mac mac;
    int8_t node_id;
    uint8_t connected;
    char user_name[33];
    uint8_t unknown0;
    int16_t ldn_version;
    uint8_t unknown1[16];
} ldn_node;

typedef struct {
    uint8_t random[16];
    uint16_t security_mode;
    uint8_t accept_policy;
    uint8_t unknown0[3];
    uint8_t node_count_max;
    uint8_t node_count;
    ldn_node nodes[LDN_NODES];
    uint16_t unknown1;
    uint16_t advertise_size;
    uint8_t advertise[LDN_ADVERTISE_MAX];
    uint8_t unknown2[148];
} ldn_network;

typedef struct {
    uint64_t local_communication_id;
    uint8_t unknown0[2];
    uint16_t scene_id;
    uint8_t unknown1[4];
} ldn_intent;

typedef struct {
    uint64_t high;
    uint64_t low;
} ldn_session;

typedef struct {
    ldn_intent intent;
    ldn_session session;
} ldn_network_id;

typedef struct {
    ldn_network_id id;
    ldn_common common;
    ldn_network network;
} ldn_network_info;

typedef struct {
    uint16_t security_mode;
    uint16_t passphrase_size;
    uint8_t passphrase[64];
} ldn_security_config;

typedef struct {
    char user_name[33];
    uint8_t unknown[15];
} ldn_user_config;

typedef struct {
    ldn_intent intent;
    uint16_t channel;
    uint8_t node_count_max;
    uint8_t unknown0;
    uint16_t ldn_version;
    uint8_t unknown1[10];
} ldn_network_config;

typedef struct {
    uint8_t random[16];
    ldn_session session;
} ldn_security_parameter;

typedef struct {
    ldn_network_id id;
    uint32_t network_type;
    ldn_mac bssid;
    ldn_ssid ssid;
    uint8_t unknown[16];
    uint32_t flags;
} ldn_scan_filter;
#pragma pack(pop)

typedef struct {
    int fd;
    uint8_t buffer[LDN_PACKET_MAX];
    uint8_t decoded[LDN_PACKET_MAX];
    size_t size;
    int connected;
    uint32_t remote_ip;
} ldn_socket;

struct dm_lan {
    pthread_mutex_t lock;
    pthread_t worker;
    atomic_int running;
    atomic_int state;
    int reason;
    int initialized;
    int mode;
    int last_error;
    uint32_t ip;
    uint32_t mask;
    uint16_t port;
    uint16_t connect_port;
    uint32_t peers[8];
    int peer_count;
    int trace;
    dm_lan_notify_fn notify;
    void *opaque;
    dm_lan_proxy_fn proxy_handler;
    void *proxy_opaque;
    dm_eglantine *room;
    ldn_socket udp;
    ldn_socket tcp;
    ldn_socket stations[LDN_NODES - 1];
    ldn_network_info info;
    ldn_network_info scans[LDN_SCAN_MAX];
    int scan_count;
    uint8_t connected_before[LDN_NODES];
};

static _Atomic uint32_t g_eglantine_ip;
static _Atomic int g_room_status_active;
static _Atomic int g_room_status_connected;
static _Atomic int g_room_status_error;
static _Atomic uint32_t g_room_status_ip;

static const char *game_name(void) {
    const char *value = getenv("DM_LAN_GAME_NAME");
    return value && *value ? value : "Mario Kart World";
}

static const char *game_ssid(void) {
    const char *value = getenv("DM_LAN_GAME_SSID");
    return value && *value ? value : "Mario Kart World LAN";
}

static uint64_t eglantine_game_id(void) {
    const char *value = getenv("DM_EGLANTINE_GAME_ID");
    return value && *value ? strtoull(value, NULL, 10) : 288445811711729664ull;
}

_Static_assert(sizeof(ldn_header) == 12, "ldn header layout");
_Static_assert(sizeof(ldn_node) == DM_LAN_NODE_SIZE, "ldn node layout");
_Static_assert(sizeof(ldn_network_info) == DM_LAN_INFO_SIZE, "ldn network info layout");
_Static_assert(sizeof(ldn_scan_filter) == DM_LAN_FILTER_SIZE, "ldn scan filter layout");
_Static_assert(sizeof(ldn_network_config) == DM_LAN_NETCFG_SIZE, "ldn network config layout");
_Static_assert(sizeof(ldn_security_config) == DM_LAN_SECCONF_SIZE, "ldn security config layout");
_Static_assert(sizeof(ldn_user_config) == DM_LAN_USERCONF_SIZE, "ldn user config layout");
_Static_assert(sizeof(ldn_security_parameter) == DM_LAN_SECPARAM_SIZE, "ldn security parameter layout");

static void tracef(dm_lan *lan, const char *format, ...) {
    if (!lan || !lan->trace) return;
    va_list args;
    va_start(args, format);
    fputs("[ldn] ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

static void write_room_error(int error);

static void sleep_ms(int milliseconds) {
    struct timespec request = {
        .tv_sec = milliseconds / 1000,
        .tv_nsec = (long)(milliseconds % 1000) * 1000000L,
    };
    while (nanosleep(&request, &request) && errno == EINTR) {}
}

int dm_lan_enabled(void) {
    const char *value = getenv("DM_LDN");
    if (!value || *value != '1' || value[1] != '\0') return 0;
    if (dm_lan_config_mode() == DM_LAN_MODE_NEXTENDO) return 0;
#ifdef DM_LAN_AUTH_STUB
    return 0;
#else
    if (!dm_lan_auth_host_enabled()) return 0;
    return dm_lan_auth_mode_allowed(
        dm_lan_config_mode() == DM_LAN_MODE_EGLANTINE);
#endif
}

int dm_lan_eglantine(void) {
    return dm_lan_config_mode() == DM_LAN_MODE_EGLANTINE;
}

#ifndef DM_LAN_RELEASE
int dm_lan_test_instance(void) {
    const char *value = getenv("DM_LAN_INSTANCE");
    if (!value) return -1;
    if (value[0] == '0' && value[1] == '\0') return 0;
    if (value[0] == '1' && value[1] == '\0') return 1;
    return -1;
}

int dm_lan_test_config(uint32_t *ip, uint32_t *mask, uint32_t *gateway) {
    int instance = dm_lan_test_instance();
    if (instance < 0) return 0;
    if (ip) *ip = 0x0a4d0002u + (uint32_t)instance;
    if (mask) *mask = 0xffffff00u;
    if (gateway) *gateway = 0x0a4d0001u;
    return 1;
}

static uint32_t test_ldn_wire_ip(uint32_t virtual_ip) {
    // Both test instances advertise 10.77.0.2/3 to the guest, while their
    // real LDN sockets bind loopback and use adjacent ports (11452/11453).
    return (virtual_ip & 0xffffff00u) == 0x0a4d0000u ? 0x7f000001u : virtual_ip;
}

static uint16_t test_ldn_wire_port(uint16_t base_port, uint32_t virtual_ip) {
    uint32_t host = virtual_ip & 0xffu;
    if ((virtual_ip & 0xffffff00u) != 0x0a4d0000u || host < 2) return base_port;
    uint32_t port = (uint32_t)base_port + host - 2u;
    return port <= UINT16_MAX ? (uint16_t)port : base_port;
}
#endif

uint64_t dm_lan_identity_u64(uint64_t salt) {
    uint32_t ip = 0;
    dm_lan_interface(&ip, NULL);
    int instance = dm_lan_test_instance();
    uint64_t value = ((uint64_t)ip << 32) | (uint32_t)(instance < 0 ? 0 : instance);
    value ^= salt + 0x9e3779b97f4a7c15ull + (value << 6) + (value >> 2);
    value ^= value >> 30;
    value *= 0xbf58476d1ce4e5b9ull;
    value ^= value >> 27;
    value *= 0x94d049bb133111ebull;
    value ^= value >> 31;
    return value ? value : salt;
}

static int interface_ignored(const char *name) {
    static const char *const prefixes[] = {
        "anpi", "awdl", "bridge", "gif", "llw", "lo", "stf", "utun", "vmnet",
    };
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++)
        if (!strncmp(name, prefixes[i], strlen(prefixes[i]))) return 1;
    return 0;
}

static uint32_t prefix_mask(int prefix) {
    if (prefix <= 0) return 0;
    if (prefix >= 32) return UINT32_MAX;
    return UINT32_MAX << (32 - prefix);
}

static int parse_ipv4_spec(const char *text, uint32_t *address, int *prefix) {
    if (!text || !*text) return 0;
    char copy[64];
    size_t length = strlen(text);
    if (length >= sizeof copy) return 0;
    memcpy(copy, text, length + 1);
    char *start = copy;
    while (*start && isspace((unsigned char)*start)) start++;
    char *end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) *--end = '\0';
    if (!*start) return 0;
    int parsed_prefix = -1;
    char *slash = strchr(start, '/');
    if (slash) {
        *slash = '\0';
        char *suffix = NULL;
        long number = strtol(slash + 1, &suffix, 10);
        if (!suffix || *suffix || number < 0 || number > 32) return 0;
        parsed_prefix = (int)number;
    }
    struct in_addr parsed;
    if (inet_pton(AF_INET, start, &parsed) != 1) return 0;
    uint32_t ip = ntohl(parsed.s_addr);
    if (!ip || ip == UINT32_MAX) return 0;
    if (address) *address = ip;
    if (prefix) *prefix = parsed_prefix;
    return 1;
}

int dm_lan_interface(uint32_t *ip, uint32_t *mask) {
    if (ip) *ip = 0;
    if (mask) *mask = 0;
    if (dm_lan_config_mode() == DM_LAN_MODE_EGLANTINE) {
        uint32_t address = atomic_load(&g_eglantine_ip);
        if (!address) address = 0xc0a8ff01u;
        if (ip) *ip = address;
        if (mask) *mask = 0xffff0000u;
        return 1;
    }
    dm_lan_room_config room_config;
    dm_lan_load_room_config(&room_config);
    int override_prefix = -1;
    uint32_t override_ip = 0;
    int has_override = room_config.local_ip[0] &&
        parse_ipv4_spec(room_config.local_ip, &override_ip, &override_prefix);
    if (room_config.local_ip[0] && !has_override) return 0;
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list)) return 0;
    struct ifaddrs *best = NULL;
    int best_score = 0;
    for (struct ifaddrs *it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET || !it->ifa_netmask) continue;
        uint32_t address = ntohl(((struct sockaddr_in *)it->ifa_addr)->sin_addr.s_addr);
        if (has_override) {
            if (!(it->ifa_flags & IFF_UP) || !(it->ifa_flags & IFF_RUNNING) ||
                (it->ifa_flags & IFF_LOOPBACK) || address != override_ip)
                continue;
            if (ip) *ip = address;
            if (mask) *mask = override_prefix >= 0
                ? prefix_mask(override_prefix)
                : ntohl(((struct sockaddr_in *)it->ifa_netmask)->sin_addr.s_addr);
            best = it;
            break;
        }
        if (!(it->ifa_flags & IFF_UP) || !(it->ifa_flags & IFF_RUNNING) ||
            (it->ifa_flags & (IFF_LOOPBACK | IFF_POINTOPOINT)) || interface_ignored(it->ifa_name))
            continue;
        int score = 1;
        if (!strncmp(it->ifa_name, "en", 2) || !strncmp(it->ifa_name, "wlan", 4)) score += 20;
        if (it->ifa_flags & IFF_BROADCAST) score += 10;
        if (score > best_score) {
            best = it;
            best_score = score;
        }
    }
    if (best) {
        if (!has_override && ip) *ip = ntohl(((struct sockaddr_in *)best->ifa_addr)->sin_addr.s_addr);
        if (!has_override && mask)
            *mask = ntohl(((struct sockaddr_in *)best->ifa_netmask)->sin_addr.s_addr);
    }
    freeifaddrs(list);
    return best != NULL;
}

static void notify_changed(dm_lan *lan) {
    if (lan && lan->notify) lan->notify(lan->opaque);
}

static void set_state(dm_lan *lan, int state) {
    int previous = atomic_exchange(&lan->state, state);
    if (previous == state) return;
    tracef(lan, "state %d -> %d", previous, state);
    notify_changed(lan);
}

static void mac_for_ip(uint32_t ip, ldn_mac *mac) {
    memset(mac, 0, sizeof(*mac));
    mac->raw[0] = 0x02;
    mac->raw[1] = 0x00;
    mac->raw[2] = (uint8_t)(ip >> 24);
    mac->raw[3] = (uint8_t)(ip >> 16);
    mac->raw[4] = (uint8_t)(ip >> 8);
    mac->raw[5] = (uint8_t)ip;
}

static void socket_close(ldn_socket *socket) {
    if (socket->fd >= 0) close(socket->fd);
    socket->fd = -1;
    socket->size = 0;
    socket->connected = 0;
}

static int socket_listen(uint32_t ip, uint16_t port, int type) {
    int fd = socket(AF_INET, type, 0);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (type == SOCK_DGRAM) setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(ip ? ip : INADDR_ANY),
    };
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) ||
        (type == SOCK_STREAM && listen(fd, 16))) {
        close(fd);
        return -1;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
}

size_t dm_lan_packet_encode(uint8_t *out, size_t capacity, uint8_t type, const void *body, size_t size) {
    if (!out || capacity < sizeof(ldn_header) || size > UINT16_MAX || sizeof(ldn_header) + size > capacity) return 0;
    ldn_header header = {
        .magic = LDN_MAGIC,
        .type = type,
        .compressed = 0,
        .length = (uint16_t)size,
        .decompressed_length = (uint16_t)size,
    };
    memcpy(out, &header, sizeof(header));
    if (size) memcpy(out + sizeof(header), body, size);
    return sizeof(header) + size;
}

static int decompress_zero_run(const uint8_t *source, size_t source_size,
                               uint8_t *output, size_t output_capacity, size_t *output_size) {
    size_t in = 0, out = 0;
    while (in < source_size) {
        uint8_t byte = source[in++];
        size_t count = 1;
        if (!byte) {
            if (in >= source_size) return 0;
            count += source[in++];
        }
        if (count > output_capacity - out) return 0;
        memset(output + out, byte, count);
        out += count;
    }
    *output_size = out;
    return 1;
}

size_t dm_lan_packet_decode_into(const uint8_t *packet, size_t size, uint8_t *type,
                                 const uint8_t **body, size_t *body_size,
                                 uint8_t *scratch, size_t scratch_size) {
    if (!packet || size < sizeof(ldn_header)) return 0;
    ldn_header header;
    memcpy(&header, packet, sizeof(header));
    if (header.magic != LDN_MAGIC || sizeof(header) + header.length > size) return 0;
    if (type) *type = header.type;
    if (!header.compressed) {
        if (body) *body = packet + sizeof(header);
        if (body_size) *body_size = header.length;
        return sizeof(header) + header.length;
    }
    if (!scratch || header.decompressed_length > scratch_size) return 0;
    size_t decoded_size = 0;
    if (!decompress_zero_run(packet + sizeof(header), header.length,
                             scratch, scratch_size, &decoded_size) ||
        decoded_size != header.decompressed_length)
        return 0;
    if (body) *body = scratch;
    if (body_size) *body_size = decoded_size;
    return sizeof(header) + header.length;
}

size_t dm_lan_packet_decode(const uint8_t *packet, size_t size, uint8_t *type,
                            const uint8_t **body, size_t *body_size) {
    return dm_lan_packet_decode_into(packet, size, type, body, body_size, NULL, 0);
}

static long send_packet(ldn_socket *socket, uint8_t type, const void *body, size_t size,
                        const struct sockaddr_in *destination) {
    uint8_t packet[sizeof(ldn_header) + DM_LAN_INFO_SIZE];
    size_t length = dm_lan_packet_encode(packet, sizeof(packet), type, body, size);
    if (!length) return -1;
    if (destination) return sendto(socket->fd, packet, length, 0, (const struct sockaddr *)destination, sizeof(*destination));
    return send(socket->fd, packet, length, MSG_NOSIGNAL);
}

static int send_ldn(dm_lan *lan, uint8_t type, const void *body, size_t size,
                    uint32_t remote_ip, int broadcast) {
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        uint32_t local_ip = lan->ip;
        tracef(lan, "Eglantine LDN send type=%u local=%u.%u.%u.%u remote=%u.%u.%u.%u broadcast=%d size=%zu",
               type, local_ip >> 24, (local_ip >> 16) & 255, (local_ip >> 8) & 255, local_ip & 255,
               remote_ip >> 24, (remote_ip >> 16) & 255, (remote_ip >> 8) & 255, remote_ip & 255,
               broadcast, size);
        return dm_eglantine_send_ldn(lan->room, type, local_ip, remote_ip, broadcast, body, size);
    }
    return -1;
}

static int send_to_station(dm_lan *lan, ldn_socket *station, uint8_t type,
                           const void *body, size_t size) {
    if (lan->mode == DM_LAN_MODE_EGLANTINE)
        return send_ldn(lan, type, body, size, station->remote_ip, 0);
    return (int)send_packet(station, type, body, size, NULL);
}

static void read_packets(dm_lan *lan, ldn_socket *socket, int datagram,
                         void (*handler)(dm_lan *, uint8_t, const uint8_t *, size_t, const struct sockaddr_in *)) {
    for (;;) {
        struct sockaddr_in from;
        socklen_t from_size = sizeof(from);
        ssize_t got = datagram
            ? recvfrom(socket->fd, socket->buffer + socket->size, sizeof(socket->buffer) - socket->size,
                       MSG_DONTWAIT, (struct sockaddr *)&from, &from_size)
            : recv(socket->fd, socket->buffer + socket->size, sizeof(socket->buffer) - socket->size, MSG_DONTWAIT);
        if (got == 0 && !datagram) {
            socket_close(socket);
            return;
        }
        if (got < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) socket_close(socket);
            return;
        }
        socket->size += (size_t)got;
        if (datagram) {
            uint8_t type;
            const uint8_t *body;
            size_t body_size;
            if (dm_lan_packet_decode_into(socket->buffer, socket->size, &type, &body, &body_size,
                                          socket->decoded, sizeof(socket->decoded)))
                handler(lan, type, body, body_size, &from);
            socket->size = 0;
            return;
        }
        while (socket->size >= sizeof(ldn_header)) {
            uint8_t type;
            const uint8_t *body;
            size_t body_size;
            size_t consumed = dm_lan_packet_decode_into(
                socket->buffer, socket->size, &type, &body, &body_size,
                socket->decoded, sizeof(socket->decoded));
            if (!consumed) {
                socket->size = 0;
                return;
            }
            handler(lan, type, body, body_size, NULL);
            memmove(socket->buffer, socket->buffer + consumed, socket->size - consumed);
            socket->size -= consumed;
        }
    }
}

static void node_changes(dm_lan *lan) {
    int changed = 0;
    for (int i = 0; i < LDN_NODES; i++) {
        uint8_t connected = lan->info.network.nodes[i].connected;
        if (connected != lan->connected_before[i]) {
            lan->connected_before[i] = connected;
            changed = 1;
        }
    }
    if (changed) notify_changed(lan);
}

static void host_sync(dm_lan *lan) {
    int count = 1;
    for (int i = 0; i < LDN_NODES - 1; i++) {
        ldn_node *node = &lan->info.network.nodes[i + 1];
        node->node_id = (int8_t)(i + 1);
        node->connected = lan->stations[i].connected != 0;
        if (node->connected) count++;
    }
    lan->info.network.node_count = (uint8_t)count;
    for (int i = 0; i < LDN_NODES - 1; i++)
        if (lan->stations[i].connected)
            send_to_station(lan, &lan->stations[i], LDN_PACKET_SYNC, &lan->info, sizeof(lan->info));
    node_changes(lan);
}

static ldn_socket *find_remote_station(dm_lan *lan, uint32_t remote_ip) {
    for (int i = 0; i < LDN_NODES - 1; i++)
        if (lan->stations[i].connected && lan->stations[i].remote_ip == remote_ip)
            return &lan->stations[i];
    return NULL;
}

static ldn_socket *free_remote_station(dm_lan *lan) {
    for (int i = 0; i < LDN_NODES - 1; i++)
        if (!lan->stations[i].connected) return &lan->stations[i];
    return NULL;
}

static void handle_udp(dm_lan *lan, uint8_t type, const uint8_t *body, size_t size,
                       const struct sockaddr_in *from) {
    tracef(lan, "UDP recv type=%u size=%zu state=%d from=%u.%u.%u.%u:%u",
           type, size, atomic_load(&lan->state),
           ntohl(from->sin_addr.s_addr) >> 24, (ntohl(from->sin_addr.s_addr) >> 16) & 255,
           (ntohl(from->sin_addr.s_addr) >> 8) & 255, ntohl(from->sin_addr.s_addr) & 255,
           ntohs(from->sin_port));
    if (type == LDN_PACKET_SCAN && atomic_load(&lan->state) == DM_LAN_AP_CREATED) {
        long sent = send_packet(&lan->udp, LDN_PACKET_SCAN_RESPONSE, &lan->info, sizeof(lan->info), from);
        tracef(lan, "UDP sent SCAN_RESPONSE size=%zu result=%ld", sizeof(lan->info), sent);
    } else if (type == LDN_PACKET_SCAN_RESPONSE && size == sizeof(ldn_network_info)) {
        ldn_network_info info;
        memcpy(&info, body, sizeof(info));
        int index = 0;
        while (index < lan->scan_count && memcmp(&lan->scans[index].common.bssid, &info.common.bssid, sizeof(ldn_mac)))
            index++;
        if (index < LDN_SCAN_MAX) {
            lan->scans[index] = info;
            if (index == lan->scan_count) lan->scan_count++;
        }
    }
}

static void handle_station(dm_lan *lan, ldn_socket *station, uint8_t type, const uint8_t *body, size_t size) {
    if (type != LDN_PACKET_CONNECT || size != sizeof(ldn_node)) {
        tracef(lan, "station sent packet %u with %zu bytes", type, size);
        return;
    }
    int index = (int)(station - lan->stations);
    memcpy(&lan->info.network.nodes[index + 1], body, sizeof(ldn_node));
    station->connected = 2;
    tracef(lan, "node %d joined", index + 1);
    host_sync(lan);
}

static void handle_host(dm_lan *lan, uint8_t type, const uint8_t *body, size_t size,
                        const struct sockaddr_in *from) {
    (void)from;
    if (type != LDN_PACKET_SYNC || size != sizeof(ldn_network_info)) return;
    memcpy(&lan->info, body, sizeof(lan->info));
    if (atomic_load(&lan->state) == DM_LAN_STA) set_state(lan, DM_LAN_STA_CONNECTED);
    node_changes(lan);
}

static void eglantine_state_changed(void *opaque, int state) {
    dm_lan *lan = opaque;
    if (!atomic_load(&lan->running)) return;
    if (state != DM_EGLANTINE_LOST && state != DM_EGLANTINE_ERROR) return;
    int error = lan->room ? dm_eglantine_error(lan->room) : DM_EGLANTINE_ERROR_CONNECT;
    if (error == DM_EGLANTINE_ERROR_NONE) error = DM_EGLANTINE_ERROR_LOST;
    atomic_store(&g_room_status_connected, 0);
    atomic_store(&g_room_status_error, error);
    pthread_mutex_lock(&lan->lock);
    if (atomic_load(&lan->state) != DM_LAN_NONE) {
        lan->last_error = state == DM_EGLANTINE_LOST ? 10 : 11;
        lan->reason = 6;
        set_state(lan, DM_LAN_ERROR);
    }
    pthread_mutex_unlock(&lan->lock);
    write_room_error(error);
}

static void write_room_error(int error) {
    const char *root = getenv("DM_ROOT");
    if (!root || !*root) return;
    char path[1024];
    if (snprintf(path, sizeof path, "%s/lan-last-error.txt", root) >= (int)sizeof path) return;
    if (error == DM_EGLANTINE_ERROR_NONE) {
        unlink(path);
        return;
    }
    FILE *file = fopen(path, "w");
    if (!file) return;
    fprintf(file, "%s\n", dm_eglantine_error_message_zh(error));
    fclose(file);
}

static void eglantine_ldn_received(void *opaque, uint8_t type, uint32_t local_ip,
                                   uint32_t remote_ip, int broadcast,
                                   const uint8_t *body, size_t size) {
    (void)broadcast;
    dm_lan *lan = opaque;
    pthread_mutex_lock(&lan->lock);
    int state = atomic_load(&lan->state);
    tracef(lan, "Eglantine LDN recv type=%u local=%u.%u.%u.%u remote=%u.%u.%u.%u broadcast=%d size=%zu state=%d",
           type, local_ip >> 24, (local_ip >> 16) & 255, (local_ip >> 8) & 255, local_ip & 255,
           remote_ip >> 24, (remote_ip >> 16) & 255, (remote_ip >> 8) & 255, remote_ip & 255,
           broadcast, size, state);
    if (type == LDN_PACKET_SCAN && state == DM_LAN_AP_CREATED) {
        send_ldn(lan, LDN_PACKET_SCAN_RESPONSE, &lan->info, sizeof(lan->info), local_ip, 0);
    } else if (type == LDN_PACKET_SCAN_RESPONSE && size == sizeof(ldn_network_info)) {
        ldn_network_info info;
        memcpy(&info, body, sizeof(info));
        int index = 0;
        while (index < lan->scan_count &&
               memcmp(&lan->scans[index].common.bssid, &info.common.bssid, sizeof(ldn_mac)))
            index++;
        if (index < LDN_SCAN_MAX) {
            lan->scans[index] = info;
            if (index == lan->scan_count) lan->scan_count++;
        }
    } else if (type == LDN_PACKET_CONNECT && state == DM_LAN_AP_CREATED &&
               size == sizeof(ldn_node)) {
        ldn_socket *station = find_remote_station(lan, local_ip);
        if (!station) station = free_remote_station(lan);
        if (station) {
            int index = (int)(station - lan->stations);
            memset(&lan->stations[index], 0, sizeof(lan->stations[index]));
            lan->stations[index].fd = -1;
            lan->stations[index].connected = 1;
            lan->stations[index].remote_ip = local_ip;
            memcpy(&lan->info.network.nodes[index + 1], body, sizeof(ldn_node));
            host_sync(lan);
        }
    } else if (type == LDN_PACKET_DISCONNECT && size == sizeof(ldn_node) &&
               state == DM_LAN_AP_CREATED) {
        ldn_socket *station = find_remote_station(lan, local_ip);
        if (station) {
            int index = (int)(station - lan->stations);
            memset(&lan->stations[index], 0, sizeof(lan->stations[index]));
            lan->stations[index].fd = -1;
            memset(&lan->info.network.nodes[index + 1], 0, sizeof(ldn_node));
            host_sync(lan);
        }
    } else if (type == LDN_PACKET_DESTROY && state == DM_LAN_STA_CONNECTED) {
        uint32_t host_ip = lan->info.network.nodes[0].ipv4;
        if (local_ip == host_ip) {
            lan->reason = 6;
            set_state(lan, DM_LAN_STA);
        }
    } else if (type == LDN_PACKET_SYNC && size == sizeof(ldn_network_info) &&
               (state == DM_LAN_STA || state == DM_LAN_STA_CONNECTED)) {
        uint32_t host_ip = lan->info.network.nodes[0].ipv4;
        ldn_network_info info;
        memcpy(&info, body, sizeof(info));
        if (local_ip == host_ip) {
            memcpy(&lan->info, &info, sizeof(lan->info));
            if (state == DM_LAN_STA) set_state(lan, DM_LAN_STA_CONNECTED);
            node_changes(lan);
        }
    } else {
        (void)remote_ip;
    }
    pthread_mutex_unlock(&lan->lock);
}

static void eglantine_proxy_received(void *opaque, const dm_eglantine_endpoint *local,
                                     const dm_eglantine_endpoint *remote, int broadcast,
                                     const uint8_t *data, size_t size) {
    dm_lan *lan = opaque;
    pthread_mutex_lock(&lan->lock);
    dm_lan_proxy_fn handler = lan->proxy_handler;
    void *handler_opaque = lan->proxy_opaque;
    if (handler)
        handler(handler_opaque, local->ip, local->port, remote->ip, remote->port,
                local->family, local->protocol, broadcast, data, size);
    pthread_mutex_unlock(&lan->lock);
}

static void read_station_packets(dm_lan *lan, ldn_socket *station) {
    for (;;) {
        ssize_t got = recv(station->fd, station->buffer + station->size,
                           sizeof(station->buffer) - station->size, MSG_DONTWAIT);
        if (got == 0) {
            socket_close(station);
            return;
        }
        if (got < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) socket_close(station);
            return;
        }
        station->size += (size_t)got;
        while (station->size >= sizeof(ldn_header)) {
            uint8_t type;
            const uint8_t *body;
            size_t body_size;
            size_t consumed = dm_lan_packet_decode_into(
                station->buffer, station->size, &type, &body, &body_size,
                station->decoded, sizeof(station->decoded));
            if (!consumed) {
                station->size = 0;
                return;
            }
            handle_station(lan, station, type, body, body_size);
            memmove(station->buffer, station->buffer + consumed, station->size - consumed);
            station->size -= consumed;
        }
    }
}

static void *worker_main(void *argument) {
    dm_lan *lan = argument;
    pthread_setname_np("mkw-ldn-lan");
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        while (atomic_load(&lan->running)) sleep_ms(50);
        return NULL;
    }
    while (atomic_load(&lan->running)) {
        struct pollfd pollers[2 + LDN_NODES - 1];
        ldn_socket *sockets[2 + LDN_NODES - 1];
        int count = 0;
        pthread_mutex_lock(&lan->lock);
        sockets[count] = &lan->udp;
        pollers[count++] = (struct pollfd){.fd = lan->udp.fd, .events = POLLIN};
        sockets[count] = &lan->tcp;
        pollers[count++] = (struct pollfd){.fd = lan->tcp.fd, .events = POLLIN};
        for (int i = 0; i < LDN_NODES - 1; i++) {
            sockets[count] = &lan->stations[i];
            pollers[count++] = (struct pollfd){.fd = lan->stations[i].fd, .events = POLLIN};
        }
        pthread_mutex_unlock(&lan->lock);
        if (poll(pollers, (nfds_t)count, 100) <= 0) continue;
        pthread_mutex_lock(&lan->lock);
        if (pollers[0].revents && sockets[0]->fd == pollers[0].fd)
            read_packets(lan, sockets[0], 1, handle_udp);
        if (pollers[1].revents && sockets[1]->fd == pollers[1].fd) {
            if (atomic_load(&lan->state) == DM_LAN_AP_CREATED) {
                int accepted = accept(sockets[1]->fd, NULL, NULL);
                int slot = 0;
                while (accepted >= 0 && slot < LDN_NODES - 1 && lan->stations[slot].fd >= 0) slot++;
                if (accepted >= 0 && slot < LDN_NODES - 1 &&
                    lan->info.network.node_count_max > 1) {
                    int flags = fcntl(accepted, F_GETFL, 0);
                    if (flags >= 0) fcntl(accepted, F_SETFL, flags | O_NONBLOCK);
                    lan->stations[slot].fd = accepted;
                    lan->stations[slot].size = 0;
                    lan->stations[slot].connected = 1;
                } else if (accepted >= 0) {
                    close(accepted);
                }
            } else if (atomic_load(&lan->state) == DM_LAN_STA ||
                       atomic_load(&lan->state) == DM_LAN_STA_CONNECTED) {
                read_packets(lan, sockets[1], 0, handle_host);
                if (sockets[1]->fd < 0 && atomic_load(&lan->state) == DM_LAN_STA_CONNECTED) {
                    lan->reason = 6;
                    set_state(lan, DM_LAN_STA);
                }
            }
        }
        for (int i = 0; i < LDN_NODES - 1; i++) {
            int at = 2 + i;
            if (pollers[at].revents && sockets[at]->fd == pollers[at].fd) {
                read_station_packets(lan, sockets[at]);
                if (sockets[at]->fd < 0) {
                    sockets[at]->connected = 0;
                    host_sync(lan);
                }
            }
        }
        pthread_mutex_unlock(&lan->lock);
    }
    return NULL;
}

dm_lan *dm_lan_create(const dm_lan_config *config, dm_lan_notify_fn notify, void *opaque) {
    dm_lan_room_config room_config;
    dm_lan_load_room_config(&room_config);
    dm_lan *lan = calloc(1, sizeof(*lan));
    if (!lan) return NULL;
    pthread_mutex_init(&lan->lock, NULL);
    atomic_init(&lan->running, 1);
    atomic_init(&lan->state, DM_LAN_NONE);
    lan->notify = notify;
    lan->opaque = opaque;
    lan->mode = room_config.mode;
    lan->port = (config && config->port) ? config->port : LDN_PORT;
    lan->connect_port = (config && config->connect_port) ? config->connect_port : lan->port;
#ifdef DM_LAN_RELEASE
    lan->trace = 0;
#else
    lan->trace = config ? config->trace : (getenv("DM_LDN_TRACE") && *getenv("DM_LDN_TRACE") == '1');
#endif
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        atomic_store(&g_room_status_active, 1);
        atomic_store(&g_room_status_connected, 0);
        atomic_store(&g_room_status_error, DM_EGLANTINE_ERROR_NONE);
        atomic_store(&g_room_status_ip, 0);
        if (!room_config.host[0]) {
            write_room_error(DM_EGLANTINE_ERROR_CONNECT);
            atomic_store(&g_room_status_error, DM_EGLANTINE_ERROR_CONNECT);
            tracef(lan, "Eglantine mode needs a room address");
            pthread_mutex_destroy(&lan->lock);
            free(lan);
            return NULL;
        }
        dm_eglantine_callbacks callbacks = {
            .state_changed = eglantine_state_changed,
            .ldn_packet = eglantine_ldn_received,
            .proxy_packet = eglantine_proxy_received,
        };
        lan->room = dm_eglantine_join(room_config.host, room_config.port, room_config.nickname,
                                      room_config.password, room_config.token, &callbacks, lan);
        if (!lan->room ||
            dm_eglantine_wait_joined(lan->room, 10000)) {
            int error = lan->room ? dm_eglantine_error(lan->room) : DM_EGLANTINE_ERROR_CONNECT;
            if (error == DM_EGLANTINE_ERROR_NONE) error = DM_EGLANTINE_ERROR_CONNECT;
            atomic_store(&g_room_status_error, error);
            write_room_error(error);
            tracef(lan, "Eglantine room %s:%u failed: %s", room_config.host, room_config.port,
                   dm_eglantine_error_message(lan->room));
            dm_eglantine_destroy(lan->room);
            pthread_mutex_destroy(&lan->lock);
            free(lan);
            return NULL;
        }
        lan->ip = dm_eglantine_fake_ip(lan->room);
        lan->mask = 0xffff0000u;
        atomic_store(&g_eglantine_ip, lan->ip);
        atomic_store(&g_room_status_ip, lan->ip);
        atomic_store(&g_room_status_error, DM_EGLANTINE_ERROR_NONE);
        atomic_store(&g_room_status_connected, 1);
        write_room_error(DM_EGLANTINE_ERROR_NONE);
        for (int i = 0; i < LDN_NODES - 1; i++) lan->stations[i].fd = -1;
        lan->udp.fd = -1;
        lan->tcp.fd = -1;
        if (pthread_create(&lan->worker, NULL, worker_main, lan)) {
            dm_eglantine_destroy(lan->room);
            pthread_mutex_destroy(&lan->lock);
            free(lan);
            return NULL;
        }
        lan->initialized = 1;
        set_state(lan, DM_LAN_INIT);
        dm_eglantine_set_game_info(lan->room, game_name(), eglantine_game_id(), 0);
        tracef(lan, "Eglantine room joined as %s at %u.%u.%u.%u", room_config.nickname,
               lan->ip >> 24, (lan->ip >> 16) & 255, (lan->ip >> 8) & 255, lan->ip & 255);
        return lan;
    }
    int direct_test = 0;
#ifndef DM_LAN_RELEASE
    if (lan->mode == DM_LAN_MODE_DIRECT) {
        int instance = dm_lan_test_instance();
        if (instance >= 0) {
            lan->ip = 0x0a4d0002u + (uint32_t)instance;
            lan->mask = 0xffffff00u;
            direct_test = 1;
        }
    }
#endif
    if (direct_test) {
        // Already configured above for the isolated single-Mac test path.
    } else if (config && config->ip) {
        lan->ip = config->ip;
        lan->mask = config->mask;
    } else if (!dm_lan_interface(&lan->ip, &lan->mask)) {
        free(lan);
        return NULL;
    }
    if (config) {
        lan->peer_count = config->peer_count > 8 ? 8 : config->peer_count;
        memcpy(lan->peers, config->peers, sizeof(lan->peers));
    }
#ifndef DM_LAN_RELEASE
    if (direct_test && !lan->peer_count) {
        lan->peers[0] = 0x0a4d0002u + (uint32_t)(dm_lan_test_instance() ^ 1);
        lan->peer_count = 1;
    }
#endif
    /*
     * macOS delivers subnet broadcast SCANs only to wildcard-bound UDP sockets.
     * Binding to lan->ip works for unicast but makes a room invisible to other
     * Macs and to Lichii's ldn_mitm client. Sends still use lan->ip/lan->mask
     * to compute the directed broadcast address.
     */
    uint32_t udp_bind = INADDR_ANY;
    uint16_t udp_port = lan->port;
#ifndef DM_LAN_RELEASE
    if (direct_test) {
        udp_bind = test_ldn_wire_ip(lan->ip);
        udp_port = test_ldn_wire_port(lan->port, lan->ip);
    }
#endif
    lan->udp.fd = socket_listen(udp_bind, udp_port, SOCK_DGRAM);
    if (lan->udp.fd < 0) {
        tracef(lan, "cannot bind UDP port %u: %s", udp_port, strerror(errno));
        pthread_mutex_destroy(&lan->lock);
        free(lan);
        return NULL;
    }
    for (int i = 0; i < LDN_NODES - 1; i++) lan->stations[i].fd = -1;
    lan->tcp.fd = -1;
    if (pthread_create(&lan->worker, NULL, worker_main, lan)) {
        socket_close(&lan->udp);
        pthread_mutex_destroy(&lan->lock);
        free(lan);
        return NULL;
    }
    lan->initialized = 1;
    set_state(lan, DM_LAN_INIT);
    return lan;
}

void dm_lan_destroy(dm_lan *lan) {
    if (!lan) return;
    atomic_store(&lan->running, 0);
    pthread_join(lan->worker, NULL);
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        atomic_store(&g_room_status_active, 0);
        atomic_store(&g_room_status_connected, 0);
        dm_eglantine_destroy(lan->room);
        atomic_store(&g_eglantine_ip, 0);
        set_state(lan, DM_LAN_NONE);
        pthread_mutex_destroy(&lan->lock);
        free(lan);
        return;
    }
    pthread_mutex_lock(&lan->lock);
    socket_close(&lan->udp);
    socket_close(&lan->tcp);
    for (int i = 0; i < LDN_NODES - 1; i++) socket_close(&lan->stations[i]);
    set_state(lan, DM_LAN_NONE);
    pthread_mutex_unlock(&lan->lock);
    pthread_mutex_destroy(&lan->lock);
    free(lan);
}

int dm_lan_state(dm_lan *lan) {
    return lan ? atomic_load(&lan->state) : DM_LAN_NONE;
}

int dm_lan_reason(dm_lan *lan) {
    return lan ? lan->reason : 0;
}

int dm_lan_last_error(dm_lan *lan) {
    return lan ? lan->last_error : 0;
}

void dm_lan_room_status_get(dm_lan_room_status *status) {
    if (!status) return;
    status->active = atomic_load(&g_room_status_active);
    status->connected = atomic_load(&g_room_status_connected);
    status->error = atomic_load(&g_room_status_error);
    status->fake_ip = atomic_load(&g_room_status_ip);
}

void *dm_lan_eglantine_room(dm_lan *lan) {
    return lan && lan->mode == DM_LAN_MODE_EGLANTINE ? lan->room : NULL;
}

int dm_lan_set_proxy_handler(dm_lan *lan, dm_lan_proxy_fn handler, void *opaque) {
    if (!lan) return -1;
    pthread_mutex_lock(&lan->lock);
    lan->proxy_handler = handler;
    lan->proxy_opaque = opaque;
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_send_proxy(dm_lan *lan, uint32_t local_ip, uint16_t local_port,
                      uint32_t remote_ip, uint16_t remote_port, uint8_t protocol,
                      int broadcast, const void *data, size_t size) {
    if (!lan || lan->mode != DM_LAN_MODE_EGLANTINE || !lan->room) return -1;
    dm_eglantine_endpoint local = {
        .ip = local_ip,
        .port = local_port,
        .family = 1,
        .protocol = protocol,
    };
    dm_eglantine_endpoint remote = {
        .ip = remote_ip,
        .port = remote_port,
        .family = 1,
        .protocol = protocol,
    };
    return dm_eglantine_send_proxy(lan->room, &local, &remote, broadcast, data, size);
}

static int reopen(dm_lan *lan, int state) {
    if (!lan || atomic_load(&lan->state) == DM_LAN_NONE) return -1;
    pthread_mutex_lock(&lan->lock);
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        for (int i = 0; i < LDN_NODES - 1; i++)
            memset(&lan->stations[i], 0, sizeof(lan->stations[i])), lan->stations[i].fd = -1;
    } else {
        socket_close(&lan->tcp);
        for (int i = 0; i < LDN_NODES - 1; i++) socket_close(&lan->stations[i]);
    }
    lan->reason = 0;
    set_state(lan, state);
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_open_access_point(dm_lan *lan) { return reopen(lan, DM_LAN_AP); }
int dm_lan_open_station(dm_lan *lan) { return reopen(lan, DM_LAN_STA); }
int dm_lan_close_access_point(dm_lan *lan) { return reopen(lan, DM_LAN_INIT); }
int dm_lan_close_station(dm_lan *lan) { return reopen(lan, DM_LAN_INIT); }

int dm_lan_disconnect(dm_lan *lan) {
    if (!lan) return -1;
    pthread_mutex_lock(&lan->lock);
    int state = atomic_load(&lan->state);
    if (state != DM_LAN_STA && state != DM_LAN_STA_CONNECTED) {
        pthread_mutex_unlock(&lan->lock);
        return -1;
    }
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        ldn_node me;
        memset(&me, 0, sizeof(me));
        for (int i = 0; i < LDN_NODES; i++)
            if (lan->info.network.nodes[i].ipv4 == lan->ip) {
                memcpy(&me, &lan->info.network.nodes[i], sizeof(me));
                break;
            }
        if (me.ipv4)
            send_ldn(lan, LDN_PACKET_DISCONNECT, &me, sizeof(me),
                     lan->info.network.nodes[0].ipv4, 0);
    } else {
        socket_close(&lan->tcp);
    }
    set_state(lan, DM_LAN_STA);
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_destroy_network(dm_lan *lan) {
    if (!lan) return -1;
    pthread_mutex_lock(&lan->lock);
    int state = atomic_load(&lan->state);
    if (state != DM_LAN_AP && state != DM_LAN_AP_CREATED) {
        pthread_mutex_unlock(&lan->lock);
        return -1;
    }
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        for (int i = 0; i < LDN_NODES - 1; i++) {
            if (!lan->stations[i].connected) continue;
            send_ldn(lan, LDN_PACKET_DESTROY, NULL, 0, lan->stations[i].remote_ip, 0);
            memset(&lan->stations[i], 0, sizeof(lan->stations[i]));
            lan->stations[i].fd = -1;
        }
    } else {
        socket_close(&lan->tcp);
        for (int i = 0; i < LDN_NODES - 1; i++) socket_close(&lan->stations[i]);
    }
    set_state(lan, DM_LAN_AP);
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

static int create_network_locked(dm_lan *lan, const ldn_network_config *network_config,
                                 const ldn_security_config *security_config,
                                 const ldn_security_parameter *security_parameter,
                                 const ldn_user_config *user_config, int version) {
    if (atomic_load(&lan->state) != DM_LAN_AP) return -1;
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        for (int i = 0; i < LDN_NODES - 1; i++) {
            memset(&lan->stations[i], 0, sizeof(lan->stations[i]));
            lan->stations[i].fd = -1;
        }
    } else {
        socket_close(&lan->tcp);
        uint32_t tcp_bind = lan->ip;
        uint16_t tcp_port = lan->port;
#ifndef DM_LAN_RELEASE
        if (lan->mode == DM_LAN_MODE_DIRECT && dm_lan_test_instance() >= 0) {
            tcp_bind = test_ldn_wire_ip(lan->ip);
            tcp_port = test_ldn_wire_port(lan->port, lan->ip);
        }
#endif
        lan->tcp.fd = socket_listen(tcp_bind, tcp_port, SOCK_STREAM);
        if (lan->tcp.fd < 0) return -1;
    }
    uint16_t advertise_size = lan->info.network.advertise_size;
    uint8_t accept_policy = lan->info.network.accept_policy;
    uint8_t advertise[LDN_ADVERTISE_MAX];
    memcpy(advertise, lan->info.network.advertise, sizeof(advertise));
    memset(&lan->info, 0, sizeof(lan->info));
    lan->info.network.advertise_size = advertise_size;
    lan->info.network.accept_policy = accept_policy;
    memcpy(lan->info.network.advertise, advertise, sizeof(advertise));
    lan->info.id.intent = network_config->intent;
    if (security_parameter) lan->info.id.session = security_parameter->session;
    else arc4random_buf(&lan->info.id.session, sizeof(lan->info.id.session));
    mac_for_ip(lan->ip, &lan->info.common.bssid);
    const char *ssid = game_ssid();
    size_t ssid_length = strlen(ssid);
    if (ssid_length > sizeof lan->info.common.ssid.raw)
        ssid_length = sizeof lan->info.common.ssid.raw;
    lan->info.common.ssid.length = (uint8_t)sizeof lan->info.common.ssid.raw;
    memset(lan->info.common.ssid.raw, ' ', sizeof lan->info.common.ssid.raw);
    memcpy(lan->info.common.ssid.raw, ssid, ssid_length);
    lan->info.common.channel = network_config->channel ? (int16_t)network_config->channel : 6;
    lan->info.common.link_level = 3;
    lan->info.common.network_type = 2;
    lan->info.network.node_count_max = network_config->node_count_max ? network_config->node_count_max : 8;
    lan->info.network.node_count = 1;
    lan->info.network.security_mode = security_config->security_mode ? security_config->security_mode : 1;
    arc4random_buf(lan->info.network.random, sizeof(lan->info.network.random));
    if (security_parameter) memcpy(lan->info.network.random, security_parameter->random, sizeof(lan->info.network.random));
    ldn_node *host = &lan->info.network.nodes[0];
    host->ipv4 = lan->ip;
    mac_for_ip(lan->ip, &host->mac);
    host->connected = 1;
    host->node_id = 0;
    host->ldn_version = (int16_t)version;
    memcpy(host->user_name, user_config->user_name, 32);
    memset(lan->connected_before, 0, sizeof(lan->connected_before));
    lan->connected_before[0] = 1;
    set_state(lan, DM_LAN_AP_CREATED);
    tracef(lan, "created network on %u.%u.%u.%u:%u", lan->ip >> 24, (lan->ip >> 16) & 255,
           (lan->ip >> 8) & 255, lan->ip & 255, lan->port);
    return 0;
}

int dm_lan_create_network(dm_lan *lan, const void *network_config, const void *security_config,
                          const void *security_parameter, const void *user_config, int version) {
    if (!lan || !network_config || !security_config || !user_config) return -1;
    pthread_mutex_lock(&lan->lock);
    int result = create_network_locked(lan, network_config, security_config, security_parameter, user_config, version);
    pthread_mutex_unlock(&lan->lock);
    return result;
}

int dm_lan_scan(dm_lan *lan, void *network_info, int *count, int capacity, const void *filter_pointer) {
    if (count) *count = 0;
    if (!lan || !network_info || capacity <= 0) return -1;
    int state = atomic_load(&lan->state);
    if (state != DM_LAN_AP_CREATED && state != DM_LAN_STA && state != DM_LAN_STA_CONNECTED)
        return -1;
    pthread_mutex_lock(&lan->lock);
    lan->scan_count = 0;
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        send_ldn(lan, LDN_PACKET_SCAN, NULL, 0, 0, 1);
    } else {
        struct sockaddr_in broadcast = {
            .sin_family = AF_INET,
            .sin_port = htons(lan->port),
            .sin_addr.s_addr = htonl((lan->ip & lan->mask) | ~lan->mask),
        };
        int test_instance = dm_lan_test_instance();
        if (test_instance < 0) {
            long sent = send_packet(&lan->udp, LDN_PACKET_SCAN, NULL, 0, &broadcast);
            tracef(lan, "UDP sent SCAN broadcast=%u.%u.%u.%u:%u result=%ld",
                   ((lan->ip & lan->mask) | ~lan->mask) >> 24,
                   (((lan->ip & lan->mask) | ~lan->mask) >> 16) & 255,
                   (((lan->ip & lan->mask) | ~lan->mask) >> 8) & 255,
                   ((lan->ip & lan->mask) | ~lan->mask) & 255, lan->port, sent);
        }
        for (int i = 0; i < lan->peer_count; i++) {
            uint32_t peer_ip = lan->peers[i];
            uint16_t peer_port = lan->port;
#ifndef DM_LAN_RELEASE
            if (test_instance >= 0) {
                peer_port = test_ldn_wire_port(lan->port, peer_ip);
                peer_ip = test_ldn_wire_ip(peer_ip);
            }
#endif
            struct sockaddr_in peer = {
                .sin_family = AF_INET,
                .sin_port = htons(peer_port),
                .sin_addr.s_addr = htonl(peer_ip),
            };
            send_packet(&lan->udp, LDN_PACKET_SCAN, NULL, 0, &peer);
        }
    }
    pthread_mutex_unlock(&lan->lock);
    sleep_ms(lan->mode == DM_LAN_MODE_EGLANTINE ? 1200 : 600);
    pthread_mutex_lock(&lan->lock);
    const ldn_scan_filter *filter = filter_pointer;
    int written = 0;
    for (int i = 0; i < lan->scan_count && written < capacity; i++) {
        ldn_network_info *candidate = &lan->scans[i];
        if (filter) {
            if ((filter->flags & 1) && filter->id.intent.local_communication_id != candidate->id.intent.local_communication_id) continue;
            if ((filter->flags & 2) && memcmp(&filter->id.session, &candidate->id.session, sizeof(filter->id.session))) continue;
            if ((filter->flags & 4) && filter->network_type != candidate->common.network_type) continue;
            if ((filter->flags & 16) &&
                (filter->ssid.length != candidate->common.ssid.length ||
                 memcmp(filter->ssid.raw, candidate->common.ssid.raw, filter->ssid.length))) continue;
            if ((filter->flags & 32) && filter->id.intent.scene_id != candidate->id.intent.scene_id) continue;
        }
        memcpy((uint8_t *)network_info + (size_t)written * sizeof(ldn_network_info), candidate, sizeof(*candidate));
        written++;
    }
    if (count) *count = written;
    pthread_mutex_unlock(&lan->lock);
    tracef(lan, "scan found %d network(s)", written);
    return 0;
}

int dm_lan_connect(dm_lan *lan, const void *network_info, const void *user_config, int version) {
    if (!lan || !network_info || !user_config) return -1;
    const ldn_network_info *info = network_info;
    if (atomic_load(&lan->state) != DM_LAN_STA || !info->network.node_count) return -1;
    uint32_t host_ip = info->network.nodes[0].ipv4;
    uint16_t connect_port = lan->connect_port;
#ifndef DM_LAN_RELEASE
    if (lan->mode == DM_LAN_MODE_DIRECT && dm_lan_test_instance() >= 0) {
        connect_port = test_ldn_wire_port(lan->port, host_ip);
        host_ip = test_ldn_wire_ip(host_ip);
    }
#endif
    if (lan->mode == DM_LAN_MODE_EGLANTINE) {
        const ldn_user_config *user = user_config;
        ldn_node me;
        memset(&me, 0, sizeof(me));
        me.ipv4 = lan->ip;
        mac_for_ip(lan->ip, &me.mac);
        me.connected = 1;
        me.ldn_version = (int16_t)version;
        memcpy(me.user_name, user->user_name, 32);
        pthread_mutex_lock(&lan->lock);
        memcpy(&lan->info, info, sizeof(lan->info));
        memset(lan->connected_before, 0, sizeof(lan->connected_before));
        lan->connected_before[0] = 1;
        int sent = send_ldn(lan, LDN_PACKET_CONNECT, &me, sizeof(me), host_ip, 0);
        pthread_mutex_unlock(&lan->lock);
        if (sent) return -1;
        for (int i = 0; i < 60 && atomic_load(&lan->state) != DM_LAN_STA_CONNECTED; i++)
            sleep_ms(100);
        return atomic_load(&lan->state) == DM_LAN_STA_CONNECTED ? 0 : -1;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    struct sockaddr_in host = {
        .sin_family = AF_INET,
        .sin_port = htons(connect_port),
        .sin_addr.s_addr = htonl(host_ip),
    };
    int result = connect(fd, (struct sockaddr *)&host, sizeof(host));
    if (result && errno == EINPROGRESS) {
        struct pollfd poller = {.fd = fd, .events = POLLOUT};
        int error = 0;
        socklen_t error_size = sizeof(error);
        result = poll(&poller, 1, 3000) == 1 &&
                 !getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &error_size) && !error ? 0 : -1;
    }
    if (result) {
        close(fd);
        return -1;
    }
    const ldn_user_config *user = user_config;
    ldn_node me;
    memset(&me, 0, sizeof(me));
    me.ipv4 = lan->ip;
    mac_for_ip(lan->ip, &me.mac);
    me.connected = 1;
    me.ldn_version = (int16_t)version;
    memcpy(me.user_name, user->user_name, 32);
    pthread_mutex_lock(&lan->lock);
    lan->tcp.fd = fd;
    lan->tcp.size = 0;
    long sent = send_packet(&lan->tcp, LDN_PACKET_CONNECT, &me, sizeof(me), NULL);
    pthread_mutex_unlock(&lan->lock);
    if (sent < 0) {
        close(fd);
        lan->tcp.fd = -1;
        return -1;
    }
    for (int i = 0; i < 30 && atomic_load(&lan->state) != DM_LAN_STA_CONNECTED; i++) sleep_ms(100);
    return atomic_load(&lan->state) == DM_LAN_STA_CONNECTED ? 0 : -1;
}

int dm_lan_connect_private(dm_lan *lan, const void *network_config, const void *security_parameter,
                           const void *user_config, int version) {
    if (!lan || !network_config || !security_parameter || !user_config) return -1;
    const ldn_network_config *network = network_config;
    const ldn_security_parameter *parameter = security_parameter;
    ldn_scan_filter filter;
    memset(&filter, 0, sizeof(filter));
    filter.id.intent = network->intent;
    filter.id.session = parameter->session;
    filter.flags = 1 | 2 | 32;
    ldn_network_info found;
    int count = 0;
    if (dm_lan_scan(lan, &found, &count, 1, &filter) || count != 1) return -1;
    return dm_lan_connect(lan, &found, user_config, version);
}

int dm_lan_network_info(dm_lan *lan, void *network_info) {
    if (!lan || !network_info) return -1;
    int state = atomic_load(&lan->state);
    if (state != DM_LAN_AP_CREATED && state != DM_LAN_STA_CONNECTED) return -1;
    pthread_mutex_lock(&lan->lock);
    memcpy(network_info, &lan->info, sizeof(lan->info));
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_ipv4(dm_lan *lan, uint32_t *ip, uint32_t *mask) {
    if (!lan) return -1;
    if (ip) *ip = lan->ip;
    if (mask) *mask = lan->mask;
    return 0;
}

#ifndef DM_LAN_RELEASE
int dm_lan_test_udp_bound_address(dm_lan *lan, uint32_t *ip, uint16_t *port) {
    if (!lan || lan->udp.fd < 0) return -1;
    struct sockaddr_in address;
    socklen_t size = sizeof(address);
    if (getsockname(lan->udp.fd, (struct sockaddr *)&address, &size)) return -1;
    if (ip) *ip = ntohl(address.sin_addr.s_addr);
    if (port) *port = ntohs(address.sin_port);
    return 0;
}
#endif

int dm_lan_security_parameter(dm_lan *lan, void *parameter) {
    if (!lan || !parameter) return -1;
    pthread_mutex_lock(&lan->lock);
    ldn_security_parameter *output = parameter;
    memcpy(output->random, lan->info.network.random, sizeof(output->random));
    output->session = lan->info.id.session;
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_network_config(dm_lan *lan, void *config) {
    if (!lan || !config) return -1;
    pthread_mutex_lock(&lan->lock);
    ldn_network_config *output = config;
    memset(output, 0, sizeof(*output));
    output->intent = lan->info.id.intent;
    output->channel = (uint16_t)lan->info.common.channel;
    output->node_count_max = lan->info.network.node_count_max;
    output->ldn_version = (uint16_t)lan->info.network.nodes[0].ldn_version;
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_set_advertise(dm_lan *lan, const void *data, uint64_t size) {
    if (!lan || size > LDN_ADVERTISE_MAX) return -1;
    pthread_mutex_lock(&lan->lock);
    if (size) memcpy(lan->info.network.advertise, data, (size_t)size);
    lan->info.network.advertise_size = (uint16_t)size;
    if (atomic_load(&lan->state) == DM_LAN_AP_CREATED) host_sync(lan);
    pthread_mutex_unlock(&lan->lock);
    return 0;
}

int dm_lan_reject(dm_lan *lan, uint32_t ip) {
    (void)lan;
    (void)ip;
    return 0;
}

int dm_lan_set_accept_policy(dm_lan *lan, int policy) {
    if (!lan) return -1;
    pthread_mutex_lock(&lan->lock);
    lan->info.network.accept_policy = (uint8_t)policy;
    pthread_mutex_unlock(&lan->lock);
    return 0;
}
