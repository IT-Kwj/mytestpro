#include "dm_lan_socket.h"
#include "dm_lan.h"
#include "dm_lan_config.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

enum {
    GUEST_FD_BASE = 128,
    GUEST_FD_MAX = 128,
    HORIZON_NONBLOCK = 0x800,
    HORIZON_POLLIN = 1,
    HORIZON_POLLOUT = 4,
    HORIZON_POLLERR = 8,
    HORIZON_POLLHUP = 0x10,
    HORIZON_POLLNVAL = 0x20,
    HORIZON_POLLRDNORM = 0x40,
    HORIZON_POLLWRNORM = 4,
    HORIZON_SOCK_RAW = 3,
    HORIZON_MSG_PEEK = 2,
    VIRTUAL_QUEUE_MAX_PACKETS = 4096,
    VIRTUAL_QUEUE_MAX_BYTES = 16 << 20,
    PARKED_UDP_MAX = 8,
    NEXTENDO_CLOSE_QUARANTINE_MS = 2000,
};

#define PARKED_UDP_NANOSECONDS (5ull * 1000ull * 1000ull * 1000ull)

enum {
    TEST_NETWORK = 0x0a4d0000u,
    TEST_MASK = 0xffffff00u,
    TEST_GATEWAY = 0x0a4d0001u,
    TEST_BROADCAST = TEST_NETWORK | ~TEST_MASK,
};

typedef struct {
    int used;
    int host;
    int type;
    uint16_t icmp_guest_id;
    uint16_t icmp_host_id;
    int protocol;
    int bound;
    int virtual;
    int room_udp;
    int connected;
    int nonblocking;
    int broadcast;
    int reuse_port;
    uint64_t share_id;
    uint64_t generation;
    uint64_t reopen_after;
    uint32_t local_ip;
    uint16_t local_port;
    uint32_t peer_ip;
    uint16_t peer_port;
    size_t queue_count;
    size_t queue_bytes;
    struct queued_packet *head;
    struct queued_packet *tail;
} guest_socket;

typedef struct queued_packet {
    struct queued_packet *next;
    uint32_t ip;
    uint16_t port;
    size_t size;
    uint8_t data[];
} queued_packet;

typedef struct {
    int32_t fd;
    int16_t events;
    int16_t revents;
} horizon_pollfd;

typedef struct {
    int used;
    int host;
    uint16_t port;
    uint64_t expires;
} parked_udp;

struct dm_lan_sockets {
    pthread_mutex_t lock;
    pthread_cond_t condition;
    guest_socket slots[GUEST_FD_MAX];
    parked_udp parked_udp[PARKED_UDP_MAX];
    uint32_t test_peer_ip[2];
    dm_lan *lan;
    void *room;
    int eglantine;
    uint64_t next_share_id;
    uint64_t next_generation;
};

static int park_udp_socket(dm_lan_sockets *sockets, int host, int type);
static int adopt_parked_udp(dm_lan_sockets *sockets, uint16_t port, int *host);
static uint64_t monotonic_nanoseconds(void);
static int trace_enabled(void);

static _Thread_local int g_socket_error;
static _Atomic uint16_t g_next_ephemeral_port = 49152;
static _Atomic unsigned g_eglantine_send_trace;
static _Atomic unsigned g_eglantine_recv_trace;

static int guest_index(int fd) {
    int index = fd - GUEST_FD_BASE;
    return index >= 0 && index < GUEST_FD_MAX ? index : -1;
}

static int virtual_enabled(dm_lan_sockets *sockets) {
    return sockets && sockets->eglantine;
}

static int nextendo_socket_mode(void) {
    return dm_lan_config_mode() == DM_LAN_MODE_NEXTENDO;
}

static int nextendo_socket_trace(void) {
    const char *trace = getenv("DM_NEXTENDO_TRACE");
    return trace && !strcmp(trace, "1");
}

static int socket_virtual(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return 0;
    pthread_mutex_lock(&sockets->lock);
    int virtual = sockets->slots[index].used && sockets->slots[index].virtual;
    pthread_mutex_unlock(&sockets->lock);
    return virtual;
}

static int socket_room_pending(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return 0;
    pthread_mutex_lock(&sockets->lock);
    int pending = sockets->slots[index].used && sockets->slots[index].room_udp &&
                  sockets->slots[index].head;
    pthread_mutex_unlock(&sockets->lock);
    return pending;
}

static int socket_room_udp(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return 0;
    pthread_mutex_lock(&sockets->lock);
    int room = sockets->slots[index].used && sockets->slots[index].room_udp;
    pthread_mutex_unlock(&sockets->lock);
    return room;
}

static void queue_free(guest_socket *slot) {
    queued_packet *packet = slot->head;
    while (packet) {
        queued_packet *next = packet->next;
        free(packet);
        packet = next;
    }
    slot->head = slot->tail = NULL;
    slot->queue_count = 0;
    slot->queue_bytes = 0;
}

static void queue_push(guest_socket *slot, uint32_t ip, uint16_t port,
                       const uint8_t *data, size_t size) {
    if (size > VIRTUAL_QUEUE_MAX_BYTES - 64) return;
    while (slot->head &&
           (slot->queue_count >= VIRTUAL_QUEUE_MAX_PACKETS ||
            slot->queue_bytes + size + 64 > VIRTUAL_QUEUE_MAX_BYTES)) {
        queued_packet *old = slot->head;
        slot->head = old->next;
        if (!slot->head) slot->tail = NULL;
        slot->queue_count--;
        slot->queue_bytes -= old->size + 64;
        free(old);
    }
    queued_packet *packet = malloc(sizeof(*packet) + size);
    if (!packet) return;
    packet->next = NULL;
    packet->ip = ip;
    packet->port = port;
    packet->size = size;
    if (size) memcpy(packet->data, data, size);
    if (slot->tail) slot->tail->next = packet;
    else slot->head = packet;
    slot->tail = packet;
    slot->queue_count++;
    slot->queue_bytes += size + 64;
}

static int protocol_for_type(int type) {
    if (type == HORIZON_SOCK_RAW) return 2;    // Eglantine Protocol::ICMP
    if (type == SOCK_STREAM) return 3;         // Eglantine Protocol::TCP
    return 4;                                  // Eglantine Protocol::UDP
}

static uint16_t ephemeral_port(void) {
    uint16_t value = atomic_fetch_add(&g_next_ephemeral_port, 1);
    return value < 49152 ? 49152 : value;
}

static int room_broadcast(uint32_t ip) {
    return ip == 0xffffffffu || ip == 0xc0a8ffffu;
}

static int room_destination(uint32_t ip) {
    return ip == 0xffffffffu || (ip & 0xffff0000u) == 0xc0a80000u;
}

static void eglantine_proxy(void *opaque, uint32_t local_ip, uint16_t local_port,
                            uint32_t remote_ip, uint16_t remote_port,
                            uint8_t family, uint8_t protocol, int broadcast,
                            const uint8_t *data, size_t size) {
    dm_lan_sockets *sockets = opaque;
    if (!sockets || family != 1) return;
    pthread_mutex_lock(&sockets->lock);
    int delivered = 0;
    for (int i = 0; i < GUEST_FD_MAX; i++) {
        guest_socket *slot = &sockets->slots[i];
        if (!slot->used || !sockets->eglantine || protocol_for_type(slot->type) != protocol)
            continue;
        if (slot->room_udp) {
            // Match Lichii/Eglantine ProxySocket: room UDP sockets are keyed
            // only by protocol, bound port and broadcast permission.
            if (slot->local_port != remote_port) continue;
            if (!slot->broadcast && broadcast) continue;
        } else {
            if (slot->local_port != remote_port) continue;
            if (!broadcast && slot->local_ip && slot->local_ip != remote_ip) continue;
            if (slot->connected &&
                (slot->peer_ip != local_ip || slot->peer_port != local_port)) continue;
        }
        queue_push(slot, local_ip, local_port, data, size);
        delivered = 1;
    }
    if (delivered) pthread_cond_broadcast(&sockets->condition);
    if (trace_enabled()) {
        unsigned sequence = atomic_fetch_add(&g_eglantine_recv_trace, 1);
        if (sequence < 64 || (sequence & 1023u) == 0) {
            fprintf(stderr,
                    "[ldn] Eglantine proxy recv #%u local=%u.%u.%u.%u:%u "
                    "remote=%u.%u.%u.%u:%u protocol=%u broadcast=%d size=%zu delivered=%d\n",
                    sequence, local_ip >> 24, (local_ip >> 16) & 255,
                    (local_ip >> 8) & 255, local_ip & 255, local_port,
                    remote_ip >> 24, (remote_ip >> 16) & 255,
                    (remote_ip >> 8) & 255, remote_ip & 255, remote_port,
                    protocol, broadcast, size, delivered);
        }
    }
    pthread_mutex_unlock(&sockets->lock);
}

static int set_error(dm_lan_sockets *sockets, int error) {
    (void)sockets;
    g_socket_error = error;
    return -1;
}

static void clear_error(dm_lan_sockets *sockets) {
    (void)sockets;
    g_socket_error = 0;
}

static int horizon_error(int error) {
    switch (error) {
        case 0: return 0;
        case EAGAIN: return 11;
        case EINPROGRESS: return 11;
        case EALREADY: return 11;
        case ENOTSOCK: return 108;
        case EDESTADDRREQ: return 121;
        case EMSGSIZE: return 122;
        case EPROTOTYPE: return 107;
        case ENOPROTOOPT: return 109;
        case EPROTONOSUPPORT: return 123;
        case EOPNOTSUPP: return 95;
        case EAFNOSUPPORT: return 106;
        case EADDRINUSE: return 112;
        case EADDRNOTAVAIL: return 125;
        case ENETDOWN: return 115;
        case ENETUNREACH: return 114;
        case ECONNABORTED: return 113;
        case ECONNRESET: return 104;
        case ENOBUFS: return 105;
        case EISCONN: return 127;
        case ENOTCONN: return 128;
        case ETIMEDOUT: return 116;
        case ECONNREFUSED: return 111;
        case EHOSTUNREACH: return 118;
        case EINVAL: return 22;
        case EBADF: return 9;
        case EFAULT: return 14;
        case EINTR: return 4;
        case EACCES: return 13;
        case ENOMEM: return 12;
        case EPIPE: return 32;
        default: return error;
    }
}

static int host_error(dm_lan_sockets *sockets) {
    return set_error(sockets, horizon_error(errno));
}

static uint16_t ipv4_checksum(const uint8_t *data, size_t size);

static uint32_t test_ip_for(int instance) {
    return TEST_NETWORK + 2u + (uint32_t)instance;
}

static uint32_t test_guest_ip_for(int instance) {
    return dm_lan_eglantine() ? 0xc0a80002u + (uint32_t)instance : test_ip_for(instance);
}

static void test_peer_path(int instance, char *path, size_t size) {
    const char *tmp = getenv("TMPDIR");
    snprintf(path, size, "%s/mkw-lan-test-%d.ip", tmp && *tmp ? tmp : "/tmp", instance);
}

static void test_publish_ip(void) {
    int instance = dm_lan_test_instance();
    if (instance < 0 || !dm_lan_eglantine()) return;
    uint32_t ip = 0, mask = 0;
    if (!dm_lan_interface(&ip, &mask) || !ip) return;
    char path[1024];
    test_peer_path(instance, path, sizeof(path));
    FILE *file = fopen(path, "w");
    if (!file) return;
    fprintf(file, "%u.%u.%u.%u\n", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    fclose(file);
}

static uint32_t test_published_ip(int instance) {
    if (instance < 0 || !dm_lan_eglantine()) return 0;
    char path[1024];
    test_peer_path(instance, path, sizeof(path));
    FILE *file = fopen(path, "r");
    if (!file) return 0;
    unsigned a = 0, b = 0, c = 0, d = 0;
    int ok = fscanf(file, "%u.%u.%u.%u", &a, &b, &c, &d) == 4;
    fclose(file);
    if (!ok || a > 255 || b > 255 || c > 255 || d > 255) return 0;
    return (a << 24) | (b << 16) | (c << 8) | d;
}

static uint32_t physical_ip(void) {
    uint32_t ip = 0, mask = 0;
    return dm_lan_interface(&ip, &mask) ? ip : 0;
}

static uint16_t test_host_port(uint16_t guest_port, int instance) {
    return guest_port ? (uint16_t)(guest_port + instance) : 0;
}

static int test_guest_port(uint16_t host_port, uint16_t *guest_port) {
    static const uint16_t known[] = {11452, 12345, 35000, 49152};
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        if (host_port == known[i] || host_port == known[i] + 1) {
            if (guest_port) *guest_port = known[i];
            return (int)(host_port - known[i]);
        }
    }
    return -1;
}

static void rewrite_test_source(dm_lan_sockets *sockets, struct sockaddr_in *from) {
    if (dm_lan_test_instance() < 0 || !from || from->sin_family != AF_INET) return;
    uint16_t guest_port = 0;
    int instance = test_guest_port(ntohs(from->sin_port), &guest_port);
    if (instance < 0) return;
    uint32_t guest_ip = 0;
    if (sockets && dm_lan_eglantine()) {
        pthread_mutex_lock(&sockets->lock);
        guest_ip = sockets->test_peer_ip[instance & 1];
        pthread_mutex_unlock(&sockets->lock);
        if (!guest_ip) guest_ip = test_published_ip(instance);
    }
    from->sin_port = htons(guest_port);
    from->sin_addr.s_addr = htonl(guest_ip ? guest_ip : test_guest_ip_for(instance));
}

static int set_icmp_ids(dm_lan_sockets *sockets, int fd, uint16_t guest_id, uint16_t host_id) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return 0;
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    if (!slot->used) {
        pthread_mutex_unlock(&sockets->lock);
        return 0;
    }
    slot->icmp_guest_id = guest_id;
    slot->icmp_host_id = host_id;
    pthread_mutex_unlock(&sockets->lock);
    return 1;
}

static int get_icmp_ids(dm_lan_sockets *sockets, int fd, uint16_t *guest_id, uint16_t *host_id) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return 0;
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    int used = slot->used && slot->type == HORIZON_SOCK_RAW;
    if (used) {
        if (guest_id) *guest_id = slot->icmp_guest_id;
        if (host_id) *host_id = slot->icmp_host_id;
    }
    pthread_mutex_unlock(&sockets->lock);
    return used;
}

static int raw_icmp_filter(dm_lan_sockets *sockets, int fd, void *packet, size_t size) {
    int instance = dm_lan_test_instance();
    if (instance < 0) return 1;
    if (!packet || size < 28) return 0;
    uint8_t *bytes = packet;
    size_t header = (bytes[0] & 0x0f) * 4;
    if (bytes[0] >> 4 != 4 || header < 20 || header + 8 > size || bytes[9] != IPPROTO_ICMP)
        return 0;
    uint8_t *icmp = bytes + header;
    uint16_t guest_id = 0, host_id = 0;
    if (!get_icmp_ids(sockets, fd, &guest_id, &host_id) || !host_id) return 0;
    uint16_t id = (uint16_t)((uint16_t)icmp[4] << 8 | icmp[5]);
    if (icmp[0] != 0 || id != host_id) return 0;
    icmp[4] = (uint8_t)(guest_id >> 8);
    icmp[5] = (uint8_t)guest_id;
    icmp[2] = 0;
    icmp[3] = 0;
    uint16_t checksum = ipv4_checksum(icmp, size - header);
    icmp[2] = (uint8_t)(checksum >> 8);
    icmp[3] = (uint8_t)checksum;
    return 1;
}

static void rewrite_test_icmp_addresses(void *packet, size_t size) {
    int instance = dm_lan_test_instance();
    if (instance < 0 || !packet || size < 20) return;
    uint8_t *bytes = packet;
    size_t header = (bytes[0] & 0x0f) * 4;
    if (bytes[0] >> 4 != 4 || header < 20 || header > size) return;
    uint32_t source = 0, destination = 0, host = physical_ip();
    memcpy(&source, bytes + 12, sizeof(source));
    memcpy(&destination, bytes + 16, sizeof(destination));
    source = ntohl(source);
    destination = ntohl(destination);
    int changed = 0;
    if (source == (host & TEST_MASK) + 1u) {
        source = TEST_GATEWAY;
        changed = 1;
    } else if (source == host) {
        source = test_ip_for(instance);
        changed = 1;
    }
    if (destination == host) {
        destination = test_ip_for(instance);
        changed = 1;
    }
    if (!changed) return;
    source = htonl(source);
    destination = htonl(destination);
    memcpy(bytes + 12, &source, sizeof(source));
    memcpy(bytes + 16, &destination, sizeof(destination));
    bytes[10] = 0;
    bytes[11] = 0;
    uint16_t checksum = ipv4_checksum(bytes, header);
    bytes[10] = (uint8_t)(checksum >> 8);
    bytes[11] = (uint8_t)checksum;
}

static int test_destinations(const struct sockaddr_in *guest, int raw, struct sockaddr_in out[2]) {
    int instance = dm_lan_test_instance();
    uint32_t host = physical_ip();
    if (instance < 0 || !host || !guest || guest->sin_family != AF_INET) return 0;
    uint32_t destination = ntohl(guest->sin_addr.s_addr);
    int direct = (destination & TEST_MASK) == TEST_NETWORK;
    int room = dm_lan_eglantine() && (destination & 0xffff0000u) == 0xc0a80000u;
    if (!direct && !room && destination != UINT32_MAX) return 0;
    uint16_t guest_port = ntohs(guest->sin_port);
    if (raw && destination == TEST_GATEWAY) {
        out[0].sin_addr.s_addr = htonl((host & TEST_MASK) + 1u);
        out[0].sin_port = 0;
        return 1;
    }
    if (destination == TEST_BROADCAST || destination == UINT32_MAX ||
        (room && (destination == 0xc0a8ffffu || destination == UINT32_MAX))) {
        int count = 0;
        for (int i = 0; i < 2; i++) {
            if (i == instance) continue;
            out[count] = *guest;
            out[count].sin_addr.s_addr = htonl(raw ? host : INADDR_LOOPBACK);
            out[count].sin_port = htons(test_host_port(guest_port, i));
            count++;
        }
        return guest_port ? count : 0;
    }
    int target = -1;
    if (destination >= test_ip_for(0) && destination <= test_ip_for(1))
        target = (int)(destination - test_ip_for(0));
    else if (room) {
        uint32_t local_ip = 0, mask = 0;
        (void)dm_lan_interface(&local_ip, &mask);
        if (destination != local_ip) target = instance == 0 ? 1 : 0;
    }
    if (target < 0 || target == instance) return 0;
    out[0] = *guest;
    out[0].sin_addr.s_addr = htonl(raw ? host : INADDR_LOOPBACK);
    out[0].sin_port = htons(test_host_port(guest_port, target));
    return 1;
}

static int trace_enabled(void) {
#ifdef DM_LAN_RELEASE
    return 0;
#else
    const char *trace = getenv("DM_LDN_TRACE");
    return trace && *trace == '1';
#endif
}

static int guest_type(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return -1;
    pthread_mutex_lock(&sockets->lock);
    int type = sockets->slots[index].used ? sockets->slots[index].type : -1;
    pthread_mutex_unlock(&sockets->lock);
    return type;
}

static void trace_raw_io(const char *operation, int fd, ssize_t result,
                         const struct sockaddr_in *address, const void *data, size_t size) {
    if (!trace_enabled()) return;
    char endpoint[INET_ADDRSTRLEN] = "-";
    if (address && address->sin_family == AF_INET)
        inet_ntop(AF_INET, &address->sin_addr, endpoint, sizeof(endpoint));
    char bytes[3 * 32 + 1] = "";
    if (data && size) {
        const uint8_t *raw = data;
        size_t shown = size < 32 ? size : 32;
        for (size_t i = 0; i < shown; i++)
            snprintf(bytes + i * 3, sizeof(bytes) - i * 3, "%02x%s", raw[i], i + 1 < shown ? " " : "");
    }
    fprintf(stderr, "[ldn] raw %s fd=%d result=%zd peer=%s:%u size=%zu bytes=%s\n",
            operation, fd, result, endpoint,
            address ? ntohs(address->sin_port) : 0, size, bytes);
}

static uint16_t ipv4_checksum(const uint8_t *data, size_t size) {
    uint32_t sum = 0;
    for (size_t i = 0; i + 1 < size; i += 2)
        sum += (uint16_t)((uint16_t)data[i] << 8 | data[i + 1]);
    if (size & 1) sum += (uint16_t)data[size - 1] << 8;
    while (sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
    return (uint16_t)~sum;
}

size_t dm_lan_sock_normalize_icmp(void *packet, size_t size, uint32_t *source) {
    if (!packet || size < 20) return size;
    uint8_t *bytes = packet;
    size_t header = (bytes[0] & 0x0f) * 4;
    if (bytes[0] >> 4 != 4 || header < 20 || header > size || bytes[9] != IPPROTO_ICMP)
        return size;
    if (source) memcpy(source, bytes + 12, sizeof(*source));
    bytes[2] = (uint8_t)(size >> 8);
    bytes[3] = (uint8_t)size;
    bytes[6] = 0;
    bytes[7] = 0;
    bytes[10] = 0;
    bytes[11] = 0;
    uint16_t checksum = ipv4_checksum(bytes, header);
    bytes[10] = (uint8_t)(checksum >> 8);
    bytes[11] = (uint8_t)checksum;
    return size;
}

static int get_host(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (index < 0) return set_error(sockets, 9);
    pthread_mutex_lock(&sockets->lock);
    int host = sockets->slots[index].used ? sockets->slots[index].host : -1;
    pthread_mutex_unlock(&sockets->lock);
    return host >= 0 ? host : set_error(sockets, 9);
}

static uint64_t nextendo_close_quarantine_nanoseconds(void) {
    long milliseconds = NEXTENDO_CLOSE_QUARANTINE_MS;
    const char *setting = getenv("DM_NEXTENDO_CLOSE_QUARANTINE_MS");
    if (setting && *setting) {
        char *end = NULL;
        long parsed = strtol(setting, &end, 10);
        if (end && !*end && parsed >= 0 && parsed <= 10000)
            milliseconds = parsed;
    }
    return (uint64_t)milliseconds * 1000000ull;
}

static void expire_retired_locked(dm_lan_sockets *sockets) {
    uint64_t now = monotonic_nanoseconds();
    for (int i = 0; i < GUEST_FD_MAX; i++) {
        guest_socket *slot = &sockets->slots[i];
        if (slot->used || slot->host < 0 || !slot->reopen_after ||
            now < slot->reopen_after)
            continue;
        close(slot->host);
        slot->host = -1;
        slot->reopen_after = 0;
    }
}

static uint64_t next_socket_generation_locked(dm_lan_sockets *sockets) {
    if (!++sockets->next_generation) ++sockets->next_generation;
    return sockets->next_generation;
}

static uint64_t next_socket_share_locked(dm_lan_sockets *sockets) {
    if (!++sockets->next_share_id) ++sockets->next_share_id;
    return sockets->next_share_id;
}

static int install_host_shared(dm_lan_sockets *sockets, int host, int type,
                               uint64_t share_id) {
    pthread_mutex_lock(&sockets->lock);
    expire_retired_locked(sockets);
    for (int i = 0; i < GUEST_FD_MAX; i++) {
        if (!sockets->slots[i].used && sockets->slots[i].host < 0) {
            sockets->slots[i] = (guest_socket){.used = 1, .host = host, .type = type, .virtual = 0};
            sockets->slots[i].share_id = share_id
                ? share_id : next_socket_share_locked(sockets);
            sockets->slots[i].generation = next_socket_generation_locked(sockets);
            clear_error(sockets);
            pthread_mutex_unlock(&sockets->lock);
            return GUEST_FD_BASE + i;
        }
    }
    pthread_mutex_unlock(&sockets->lock);
    close(host);
    return set_error(sockets, 24);
}

static int install_host(dm_lan_sockets *sockets, int host, int type) {
    return install_host_shared(sockets, host, type, 0);
}

static int install_virtual(dm_lan_sockets *sockets, int type) {
    pthread_mutex_lock(&sockets->lock);
    expire_retired_locked(sockets);
    for (int i = 0; i < GUEST_FD_MAX; i++) {
        if (!sockets->slots[i].used && sockets->slots[i].host < 0) {
            sockets->slots[i] = (guest_socket){
                .used = 1,
                .host = -1,
                .type = type,
                .virtual = 1,
                .protocol = protocol_for_type(type),
            };
            sockets->slots[i].share_id = next_socket_share_locked(sockets);
            sockets->slots[i].generation = next_socket_generation_locked(sockets);
            clear_error(sockets);
            pthread_mutex_unlock(&sockets->lock);
            return GUEST_FD_BASE + i;
        }
    }
    pthread_mutex_unlock(&sockets->lock);
    return set_error(sockets, 24);
}

dm_lan_sockets *dm_lan_sockets_create(void) {
    dm_lan_sockets *sockets = calloc(1, sizeof(*sockets));
    if (!sockets) return NULL;
    pthread_mutex_init(&sockets->lock, NULL);
    pthread_cond_init(&sockets->condition, NULL);
    for (int i = 0; i < GUEST_FD_MAX; i++) sockets->slots[i].host = -1;
    return sockets;
}

int dm_lan_sockets_use_lan(dm_lan_sockets *sockets, dm_lan *lan) {
    if (!sockets) return -1;
    int eglantine = dm_lan_eglantine();
    void *room = dm_lan_eglantine_room(lan);
    pthread_mutex_lock(&sockets->lock);
    dm_lan *previous = sockets->lan;
    int changed = sockets->lan != lan || sockets->room != room;
    sockets->lan = lan;
    sockets->room = room;
    sockets->eglantine = eglantine;
    pthread_mutex_unlock(&sockets->lock);
    if (changed && previous && previous != lan)
        dm_lan_set_proxy_handler(previous, NULL, NULL);
    if (changed && lan)
        dm_lan_set_proxy_handler(lan, room ? eglantine_proxy : NULL, room ? sockets : NULL);
    if (lan) test_publish_ip();
    return sockets->eglantine;
}

void dm_lan_sockets_forget_lan(dm_lan_sockets *sockets, dm_lan *lan) {
    if (!sockets) return;
    pthread_mutex_lock(&sockets->lock);
    int matches = sockets->lan == lan;
    if (matches) {
        sockets->lan = NULL;
        sockets->room = NULL;
        sockets->eglantine = 1;
    }
    pthread_mutex_unlock(&sockets->lock);
    if (matches) dm_lan_set_proxy_handler(lan, NULL, NULL);
}

void dm_lan_sockets_destroy(dm_lan_sockets *sockets) {
    if (!sockets) return;
    if (sockets->lan) dm_lan_set_proxy_handler(sockets->lan, NULL, NULL);
    for (int i = 0; i < PARKED_UDP_MAX; i++) {
        if (sockets->parked_udp[i].used) close(sockets->parked_udp[i].host);
    }
    for (int i = 0; i < GUEST_FD_MAX; i++) {
        if (sockets->slots[i].host >= 0)
            close(sockets->slots[i].host);
        queue_free(&sockets->slots[i]);
    }
    pthread_cond_destroy(&sockets->condition);
    pthread_mutex_destroy(&sockets->lock);
    free(sockets);
}

int dm_lan_sock_error(dm_lan_sockets *sockets) {
    return sockets ? g_socket_error : 115;
}

void dm_lan_sock_set_error(dm_lan_sockets *sockets, int error) {
    if (sockets) g_socket_error = error;
}

int dm_lan_sock_socket(dm_lan_sockets *sockets, int family, int type, int protocol) {
    if (!sockets) return -1;
    if (virtual_enabled(sockets) && family == AF_INET && type == HORIZON_SOCK_RAW) {
        return install_virtual(sockets, type);
    }
    if (family == AF_INET && type == HORIZON_SOCK_RAW && protocol == IPPROTO_ICMP) {
        // Pia's IcmpSocket/PingJob asks for SOCK_RAW, which macOS reserves for
        // root. Its unprivileged ICMP datagram socket has the same message API.
        int host = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
        if (host < 0) return host_error(sockets);
        fcntl(host, F_SETFD, FD_CLOEXEC);
        return install_host(sockets, host, HORIZON_SOCK_RAW);
    }
    if (family != AF_INET || (type != SOCK_DGRAM && type != SOCK_STREAM)) return set_error(sockets, 106);
    if ((type == SOCK_DGRAM && protocol && protocol != IPPROTO_UDP) ||
        (type == SOCK_STREAM && protocol && protocol != IPPROTO_TCP))
        return set_error(sockets, 123);
    int host = socket(AF_INET, type, protocol);
    if (host < 0) return host_error(sockets);
    fcntl(host, F_SETFD, FD_CLOEXEC);
    return install_host(sockets, host, type);
}

int dm_lan_sock_type(dm_lan_sockets *sockets, int fd) {
    return guest_type(sockets, fd);
}

int dm_lan_sock_close(dm_lan_sockets *sockets, int fd) {
    int index = guest_index(fd);
    if (!sockets || index < 0) return set_error(sockets, 9);
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    if (!slot->used) {
        pthread_mutex_unlock(&sockets->lock);
        return set_error(sockets, 9);
    }
    if (slot->virtual) {
        queue_free(slot);
        slot->used = 0;
        slot->host = -1;
        pthread_cond_broadcast(&sockets->condition);
        pthread_mutex_unlock(&sockets->lock);
        clear_error(sockets);
        return 0;
    }
    int host = slot->host;
    int type = slot->type;
    int bound = slot->bound && !slot->room_udp;
    if (nextendo_socket_mode() && type == SOCK_STREAM && host >= 0) {
        uint64_t share_id = slot->share_id;
        uint64_t reopen_after =
            monotonic_nanoseconds() + nextendo_close_quarantine_nanoseconds();
        int hosts[GUEST_FD_MAX];
        int host_count = 0;
        for (int i = 0; i < GUEST_FD_MAX; i++) {
            guest_socket *shared = &sockets->slots[i];
            if (!shared->used || shared->host < 0 ||
                shared->share_id != share_id)
                continue;
            hosts[host_count++] = shared->host;
            queue_free(shared);
            shared->used = 0;
            shared->virtual = 0;
            shared->bound = 0;
            shared->room_udp = 0;
            shared->connected = 0;
            shared->nonblocking = 0;
            shared->reopen_after = reopen_after;
        }
        pthread_cond_broadcast(&sockets->condition);
        pthread_mutex_unlock(&sockets->lock);
        // Wake poll/select waiters before the descriptor can be reused. The
        // descriptor itself stays open during the quarantine so a gRPC worker
        // cannot mistake a new socket for the one it is tearing down.
        for (int i = 0; i < host_count; i++)
            (void)shutdown(hosts[i], SHUT_RDWR);
        clear_error(sockets);
        if (nextendo_socket_trace())
            fprintf(stderr,
                    "[lan] nextendo: quarantined stream fd=%d host=%d for %d ms\n",
                    fd, host, NEXTENDO_CLOSE_QUARANTINE_MS);
        return 0;
    }
    slot->used = 0;
    slot->host = -1;
    pthread_mutex_unlock(&sockets->lock);
    if (bound && park_udp_socket(sockets, host, type)) {
        clear_error(sockets);
        return 0;
    }
    if (close(host)) return host_error(sockets);
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_duplicate(dm_lan_sockets *sockets, int fd, unsigned flags) {
    (void)flags;
    int index = guest_index(fd);
    if (!sockets || index < 0) return set_error(sockets, 9);
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    if (!slot->used || slot->host < 0 || slot->virtual) {
        pthread_mutex_unlock(&sockets->lock);
        return set_error(sockets, 9);
    }
    int duplicate = dup(slot->host);
    int type = slot->type;
    uint64_t share_id = slot->share_id;
    pthread_mutex_unlock(&sockets->lock);
    if (duplicate < 0) return host_error(sockets);
    fcntl(duplicate, F_SETFD, FD_CLOEXEC);
    if (!nextendo_socket_mode())
        share_id = 0;
    return install_host_shared(sockets, duplicate, type, share_id);
}

static int read_address(const void *address, unsigned size, struct sockaddr_in *out) {
    if (!address || size < 16) return -1;
    const uint8_t *bytes = address;
    if (bytes[1] != AF_INET || (bytes[0] && bytes[0] != 16)) return -1;
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_len = sizeof(*out);
    memcpy(&out->sin_port, bytes + 2, 2);
    memcpy(&out->sin_addr, bytes + 4, 4);
    return 0;
}

static void write_address(void *address, unsigned *size, const struct sockaddr_in *in) {
    if (!address || !size) return;
    uint8_t bytes[16] = {16, AF_INET};
    memcpy(bytes + 2, &in->sin_port, 2);
    memcpy(bytes + 4, &in->sin_addr, 4);
    memcpy(address, bytes, *size < sizeof(bytes) ? *size : sizeof(bytes));
    *size = sizeof(bytes);
}

int dm_lan_sock_bind(dm_lan_sockets *sockets, int fd, const void *address, unsigned size) {
    int index = guest_index(fd);
    struct sockaddr_in in;
    if (index < 0 || read_address(address, size, &in)) return set_error(sockets, 22);
    int virtual = 0;
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    if (!slot->used) {
        pthread_mutex_unlock(&sockets->lock);
        return set_error(sockets, 9);
    }
    uint32_t requested_ip = ntohl(in.sin_addr.s_addr);
    uint16_t requested_port = ntohs(in.sin_port);
    if (slot->virtual) {
        slot->local_ip = requested_ip;
        slot->local_port = requested_port ? requested_port : ephemeral_port();
        slot->bound = 1;
        virtual = 1;
    }
    pthread_mutex_unlock(&sockets->lock);
    if (virtual) {
        clear_error(sockets);
        return 0;
    }
    int room_udp = virtual_enabled(sockets) && slot->type == SOCK_DGRAM &&
                   (requested_ip >> 24) != 127;
    uint16_t guest_port = requested_port;
    if (room_udp && !guest_port) guest_port = ephemeral_port();
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (adopt_parked_udp(sockets, requested_port, &host)) {
        pthread_mutex_lock(&sockets->lock);
        slot->host = host;
        slot->bound = 1;
        slot->local_ip = requested_ip;
        slot->local_port = guest_port;
        pthread_mutex_unlock(&sockets->lock);
        clear_error(sockets);
        return 0;
    }
    int instance = dm_lan_test_instance();
    if (instance >= 0 && in.sin_port) {
        uint32_t requested = ntohl(in.sin_addr.s_addr);
        uint16_t guest_port = ntohs(in.sin_port);
        if (requested == INADDR_ANY || (requested & TEST_MASK) == TEST_NETWORK)
            in.sin_addr.s_addr = htonl(INADDR_ANY);
        in.sin_port = htons(test_host_port(guest_port, instance));
        if (trace_enabled())
            fprintf(stderr, "[ldn] single-Mac bind fd=%d guest-port=%u host-port=%u\n",
                    fd, (unsigned)guest_port, (unsigned)ntohs(in.sin_port));
    }
    struct sockaddr_in host_bind = in;
    if (room_udp) {
        // Pia may bind the Eglantine virtual address (for example
        // 192.168.x.x). macOS has no such interface address, so keep the
        // guest-visible endpoint in the slot and bind the real helper socket
        // to INADDR_ANY.
        host_bind.sin_addr.s_addr = htonl(INADDR_ANY);
        if (!requested_port) host_bind.sin_port = 0;
    }
    int result = bind(host, (struct sockaddr *)&host_bind, sizeof(host_bind));
    if (guest_type(sockets, fd) == HORIZON_SOCK_RAW)
        trace_raw_io("bind", fd, result, &host_bind, NULL, 0);
    if (result) return host_error(sockets);
    pthread_mutex_lock(&sockets->lock);
    slot->room_udp = room_udp;
    slot->protocol = room_udp ? 4 : slot->protocol;
    slot->local_ip = requested_ip;
    slot->local_port = guest_port;
    slot->bound = 1;
    pthread_mutex_unlock(&sockets->lock);
    if (room_udp && trace_enabled())
        fprintf(stderr,
                "[ldn] Eglantine UDP mirror fd=%d requested=%u.%u.%u.%u:%u guest-port=%u host-port=%u\n",
                fd, requested_ip >> 24, (requested_ip >> 16) & 255,
                (requested_ip >> 8) & 255, requested_ip & 255,
                (unsigned)requested_port, (unsigned)guest_port,
                (unsigned)ntohs(host_bind.sin_port));
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_connect(dm_lan_sockets *sockets, int fd, const void *address, unsigned size) {
    if (socket_virtual(sockets, fd)) {
        int index = guest_index(fd);
        if (index < 0) return set_error(sockets, 9);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        if (size >= 2 && ((const uint8_t *)address)[1] == 0) {
            slot->connected = 0;
            slot->peer_ip = slot->peer_port = 0;
        } else {
            struct sockaddr_in in;
            if (read_address(address, size, &in)) {
                pthread_mutex_unlock(&sockets->lock);
                return set_error(sockets, 22);
            }
            slot->peer_ip = ntohl(in.sin_addr.s_addr);
            slot->peer_port = ntohs(in.sin_port);
            slot->connected = 1;
        }
        pthread_mutex_unlock(&sockets->lock);
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (size >= 2 && ((const uint8_t *)address)[1] == 0) {
        int index = guest_index(fd);
        if (index >= 0) {
            pthread_mutex_lock(&sockets->lock);
            if (sockets->slots[index].used && sockets->slots[index].room_udp) {
                sockets->slots[index].connected = 0;
                sockets->slots[index].peer_ip = 0;
                sockets->slots[index].peer_port = 0;
            }
            pthread_mutex_unlock(&sockets->lock);
        }
        struct sockaddr_in unspec = {.sin_family = AF_UNSPEC};
        if (connect(host, (struct sockaddr *)&unspec, sizeof(unspec))) return host_error(sockets);
        clear_error(sockets);
        return 0;
    }
    struct sockaddr_in in;
    if (read_address(address, size, &in)) return set_error(sockets, 22);
    int index = guest_index(fd);
    int room_udp = 0;
    if (index >= 0) {
        pthread_mutex_lock(&sockets->lock);
        room_udp = sockets->slots[index].used && sockets->slots[index].room_udp;
        if (room_udp) {
            sockets->slots[index].peer_ip = ntohl(in.sin_addr.s_addr);
            sockets->slots[index].peer_port = ntohs(in.sin_port);
            sockets->slots[index].connected = 1;
        }
        pthread_mutex_unlock(&sockets->lock);
    }
    if (room_udp && room_destination(ntohl(in.sin_addr.s_addr))) {
        clear_error(sockets);
        return 0;
    }
    struct sockaddr_in mapped[2];
    int count = test_destinations(&in, guest_type(sockets, fd) == HORIZON_SOCK_RAW, mapped);
    int result = connect(host, (struct sockaddr *)(count ? &mapped[0] : &in), sizeof(in));
    if (guest_type(sockets, fd) == HORIZON_SOCK_RAW)
        trace_raw_io("connect", fd, result, &in, NULL, 0);
    if (result) return host_error(sockets);
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_listen(dm_lan_sockets *sockets, int fd, int backlog) {
    if (socket_virtual(sockets, fd)) {
        if (guest_index(fd) < 0) return set_error(sockets, 9);
        (void)backlog;
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (listen(host, backlog)) return host_error(sockets);
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_accept(dm_lan_sockets *sockets, int fd, void *address, unsigned *size) {
    if (socket_virtual(sockets, fd)) {
        if (guest_index(fd) < 0) return set_error(sockets, 9);
        return set_error(sockets, 11);
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    struct sockaddr_in peer;
    socklen_t peer_size = sizeof(peer);
    int accepted = accept(host, (struct sockaddr *)&peer, &peer_size);
    if (accepted < 0) return host_error(sockets);
    fcntl(accepted, F_SETFD, FD_CLOEXEC);
    rewrite_test_source(sockets, &peer);
    write_address(address, size, &peer);
    return install_host(sockets, accepted, SOCK_STREAM);
}

int dm_lan_sock_name(dm_lan_sockets *sockets, int fd, void *address, unsigned *size, int peer) {
    if (socket_virtual(sockets, fd)) {
        int index = guest_index(fd);
        if (index < 0 || !address || !size) return set_error(sockets, 22);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        if (peer && !slot->connected) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 128);
        }
        uint32_t ip = peer ? slot->peer_ip : slot->local_ip;
        uint16_t port = peer ? slot->peer_port : slot->local_port;
        pthread_mutex_unlock(&sockets->lock);
        if (!ip) {
            uint32_t mask = 0;
            if (!dm_lan_interface(&ip, &mask)) ip = 0;
        }
        struct sockaddr_in in = {
            .sin_family = AF_INET,
            .sin_port = htons(port),
            .sin_addr.s_addr = htonl(ip),
        };
        write_address(address, size, &in);
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (!address || !size) return set_error(sockets, 22);
    struct sockaddr_in in;
    socklen_t in_size = sizeof(in);
    int result = peer ? getpeername(host, (struct sockaddr *)&in, &in_size)
                      : getsockname(host, (struct sockaddr *)&in, &in_size);
    if (result) return host_error(sockets);
    int index = guest_index(fd);
    int room_udp = 0;
    uint32_t room_ip = 0;
    uint16_t room_port = 0;
    if (index >= 0) {
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (slot->used && slot->room_udp) {
            room_udp = 1;
            room_ip = peer ? slot->peer_ip : slot->local_ip;
            room_port = peer ? slot->peer_port : slot->local_port;
        }
        pthread_mutex_unlock(&sockets->lock);
    }
    if (room_udp) {
        if (!room_ip) {
            uint32_t mask = 0;
            (void)dm_lan_interface(&room_ip, &mask);
        }
        in.sin_addr.s_addr = htonl(room_ip);
        in.sin_port = htons(room_port);
    }
    int instance = dm_lan_test_instance();
    if (instance >= 0) {
        uint16_t guest_port = 0;
        int source_instance = test_guest_port(ntohs(in.sin_port), &guest_port);
        if (source_instance >= 0) {
            in.sin_port = htons(guest_port);
            in.sin_addr.s_addr = htonl(test_ip_for(peer ? source_instance : instance));
        }
    }
    write_address(address, size, &in);
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_fcntl(dm_lan_sockets *sockets, int fd, int command, int value) {
    if (socket_virtual(sockets, fd)) {
        int index = guest_index(fd);
        if (index < 0) return set_error(sockets, 9);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        if (command == 3) {
            int flags = slot->nonblocking ? HORIZON_NONBLOCK : 0;
            pthread_mutex_unlock(&sockets->lock);
            clear_error(sockets);
            return flags;
        }
        if (command == 4) {
            slot->nonblocking = (value & HORIZON_NONBLOCK) != 0;
            pthread_mutex_unlock(&sockets->lock);
            clear_error(sockets);
            return 0;
        }
        pthread_mutex_unlock(&sockets->lock);
        return set_error(sockets, 22);
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    int flags = fcntl(host, F_GETFL, 0);
    if (flags < 0) return host_error(sockets);
    if (command == 3) {
        clear_error(sockets);
        return flags & O_NONBLOCK ? HORIZON_NONBLOCK : 0;
    }
    if (command == 4) {
        flags = value & HORIZON_NONBLOCK ? flags | O_NONBLOCK : flags & ~O_NONBLOCK;
        if (fcntl(host, F_SETFL, flags)) return host_error(sockets);
        clear_error(sockets);
        return 0;
    }
    return set_error(sockets, 22);
}

static int host_option(int option, int *host) {
    switch (option) {
        case 4: *host = SO_REUSEADDR; return 0;
        case 0x8: *host = SO_KEEPALIVE; return 0;
        case 0x20: *host = SO_BROADCAST; return 0;
        case 0x80: *host = SO_LINGER; return 0;
        case 0x200: *host = SO_REUSEPORT; return 0;
        case 0x10000: *host = SO_REUSEPORT; return 0;
        case 0x1001: *host = SO_SNDBUF; return 0;
        case 0x1002: *host = SO_RCVBUF; return 0;
        case 0x1005: *host = SO_SNDTIMEO; return 0;
        case 0x1006: *host = SO_RCVTIMEO; return 0;
        case 0x1007: *host = SO_ERROR; return 0;
        default: return -1;
    }
}

static uint64_t monotonic_nanoseconds(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return 0;
    return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
}

static void drop_expired_parked_udp(dm_lan_sockets *sockets, uint64_t now) {
    for (int i = 0; i < PARKED_UDP_MAX; i++) {
        parked_udp *parked = &sockets->parked_udp[i];
        if (!parked->used || parked->expires > now) continue;
        close(parked->host);
        memset(parked, 0, sizeof(*parked));
    }
}

static int park_udp_socket(dm_lan_sockets *sockets, int host, int type) {
    if (!sockets || host < 0 || type != SOCK_DGRAM || !nextendo_socket_mode()) return 0;

    struct sockaddr_in local;
    socklen_t local_size = sizeof(local);
    if (getsockname(host, (struct sockaddr *)&local, &local_size) ||
        local.sin_family != AF_INET || !local.sin_port)
        return 0;

    struct sockaddr_in peer;
    socklen_t peer_size = sizeof(peer);
    if (getpeername(host, (struct sockaddr *)&peer, &peer_size) == 0) return 0;

    uint16_t port = ntohs(local.sin_port);
    uint64_t now = monotonic_nanoseconds();
    pthread_mutex_lock(&sockets->lock);
    drop_expired_parked_udp(sockets, now);

    parked_udp *free_entry = NULL;
    for (int i = 0; i < PARKED_UDP_MAX; i++) {
        parked_udp *parked = &sockets->parked_udp[i];
        if (parked->used && parked->port == port) {
            close(parked->host);
            memset(parked, 0, sizeof(*parked));
        }
        if (!parked->used && !free_entry) free_entry = parked;
    }
    if (!free_entry) {
        pthread_mutex_unlock(&sockets->lock);
        return 0;
    }

    *free_entry = (parked_udp){
        .used = 1,
        .host = host,
        .port = port,
        .expires = now + PARKED_UDP_NANOSECONDS,
    };
    pthread_mutex_unlock(&sockets->lock);
    if (nextendo_socket_trace())
        fprintf(stderr, "[lan] nextendo: parked udp/%u to keep its NAT mapping alive\n",
                (unsigned)port);
    return 1;
}

static int adopt_parked_udp(dm_lan_sockets *sockets, uint16_t port, int *host) {
    if (!sockets || !host || !port || !nextendo_socket_mode()) return 0;

    uint64_t now = monotonic_nanoseconds();
    pthread_mutex_lock(&sockets->lock);
    drop_expired_parked_udp(sockets, now);
    for (int i = 0; i < PARKED_UDP_MAX; i++) {
        parked_udp *parked = &sockets->parked_udp[i];
        if (!parked->used || parked->port != port) continue;
        int previous = *host;
        *host = parked->host;
        memset(parked, 0, sizeof(*parked));
        pthread_mutex_unlock(&sockets->lock);
        close(previous);
        if (nextendo_socket_trace())
            fprintf(stderr, "[lan] nextendo: reused parked udp/%u socket\n",
                    (unsigned)port);
        return 1;
    }
    pthread_mutex_unlock(&sockets->lock);
    return 0;
}

int dm_lan_sock_setopt(dm_lan_sockets *sockets, int fd, int level, int option, const void *value, unsigned size) {
    if (socket_virtual(sockets, fd)) {
        int index = guest_index(fd);
        if (index < 0) return set_error(sockets, 9);
        if (level != 0xffff || !value) return set_error(sockets, 109);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        if (option == 0x20 && size >= sizeof(uint32_t)) {
            uint32_t enabled = 0;
            memcpy(&enabled, value, sizeof(enabled));
            slot->broadcast = enabled != 0;
        }
        pthread_mutex_unlock(&sockets->lock);
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (level == 6 && option == 1 && size >= sizeof(int)) {
        if (setsockopt(host, IPPROTO_TCP, TCP_NODELAY, value, sizeof(int)))
            return host_error(sockets);
        clear_error(sockets);
        return 0;
    }
    if (level == IPPROTO_IP && value) {
        int mapped = 0;
        if (option == 3) mapped = IP_TOS;
        else if (option == 4) mapped = IP_TTL;
        if (mapped) {
            if (setsockopt(host, IPPROTO_IP, mapped, value,
                           size >= sizeof(int) ? sizeof(int) : size))
                return host_error(sockets);
            clear_error(sockets);
            return 0;
        }
        if (nextendo_socket_mode()) {
            clear_error(sockets);
            return 0;
        }
    }
    if (level != 0xffff || !value) return set_error(sockets, 109);
    // NPLN's gRPC sets this no-SIGPIPE/private option on its client socket.
    // The host does not need it; accepting it avoids closing a healthy fd.
    if ((unsigned)option == 0x80000001u) {
        clear_error(sockets);
        return 0;
    }
    int mapped;
    if (host_option(option, &mapped)) {
        if (virtual_enabled(sockets) &&
            (option == 0x200 || option == 0x800 || option == 0x1000 ||
             option == 0x2000 || option == 0x4000 || option == 0x8000)) {
            if (option == 0x200 && size >= sizeof(uint32_t)) {
                int index = guest_index(fd);
                uint32_t enabled = 0;
                memcpy(&enabled, value, sizeof(enabled));
                if (index >= 0) {
                    pthread_mutex_lock(&sockets->lock);
                    if (sockets->slots[index].used) sockets->slots[index].reuse_port = enabled != 0;
                    pthread_mutex_unlock(&sockets->lock);
                }
            }
            clear_error(sockets);
            return 0;
        }
        if (nextendo_socket_mode()) {
            clear_error(sockets);
            return 0;
        }
        return set_error(sockets, 109);
    }
    if ((option == 0x1005 || option == 0x1006) && size >= 16) {
        int64_t timeval[2];
        memcpy(timeval, value, sizeof(timeval));
        struct timeval tv = {.tv_sec = timeval[0], .tv_usec = timeval[1]};
        if (setsockopt(host, SOL_SOCKET, mapped, &tv, sizeof(tv))) return host_error(sockets);
    } else if (setsockopt(host, SOL_SOCKET, mapped, value, size)) {
        return host_error(sockets);
    }
    if (option == 0x20 && size >= sizeof(uint32_t)) {
        int index = guest_index(fd);
        uint32_t enabled = 0;
        memcpy(&enabled, value, sizeof(enabled));
        if (index >= 0) {
            pthread_mutex_lock(&sockets->lock);
            if (sockets->slots[index].used) sockets->slots[index].broadcast = enabled != 0;
            pthread_mutex_unlock(&sockets->lock);
        }
    }
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_getopt(dm_lan_sockets *sockets, int fd, int level, int option, void *value, unsigned *size) {
    if (socket_virtual(sockets, fd)) {
        int index = guest_index(fd);
        if (index < 0 || !value || !size) return set_error(sockets, 22);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        if (option == 0x1008) {
            if (*size < sizeof(int32_t)) {
                pthread_mutex_unlock(&sockets->lock);
                return set_error(sockets, 22);
            }
            int32_t type = slot->type;
            memcpy(value, &type, sizeof(type));
            *size = sizeof(type);
        } else if (option == 0x20) {
            if (*size < sizeof(uint32_t)) {
                pthread_mutex_unlock(&sockets->lock);
                return set_error(sockets, 22);
            }
            uint32_t enabled = (uint32_t)slot->broadcast;
            memcpy(value, &enabled, sizeof(enabled));
            *size = sizeof(enabled);
        } else {
            uint32_t zero = 0;
            unsigned used = *size < sizeof(zero) ? *size : (unsigned)sizeof(zero);
            memcpy(value, &zero, used);
            *size = used;
        }
        pthread_mutex_unlock(&sockets->lock);
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (level == 6 && option == 1 && value && size) {
        socklen_t length = *size;
        if (getsockopt(host, IPPROTO_TCP, TCP_NODELAY, value, &length))
            return host_error(sockets);
        *size = length;
        clear_error(sockets);
        return 0;
    }
    if (level == IPPROTO_IP && value && size) {
        int mapped = 0;
        if (option == 3) mapped = IP_TOS;
        else if (option == 4) mapped = IP_TTL;
        if (mapped) {
            socklen_t length = *size;
            if (getsockopt(host, IPPROTO_IP, mapped, value, &length))
                return host_error(sockets);
            *size = length;
            clear_error(sockets);
            return 0;
        }
        if (nextendo_socket_mode()) {
            memset(value, 0, *size);
            clear_error(sockets);
            return 0;
        }
    }
    if (level != 0xffff || !value || !size) return set_error(sockets, 109);
    if (option == 0x1008) {   // SO_TYPE: keep the Horizon type for Pia's raw ICMP socket
        int index = guest_index(fd);
        if (index < 0) return set_error(sockets, 9);
        if (*size < sizeof(int32_t)) return set_error(sockets, 22);
        pthread_mutex_lock(&sockets->lock);
        int32_t type = sockets->slots[index].type;
        pthread_mutex_unlock(&sockets->lock);
        memcpy(value, &type, sizeof(type));
        *size = sizeof(type);
        clear_error(sockets);
        return 0;
    }
    int mapped;
    if (host_option(option, &mapped)) return set_error(sockets, 109);
    socklen_t length = *size;
    if (getsockopt(host, SOL_SOCKET, mapped, value, &length)) return host_error(sockets);
    *size = length;
    clear_error(sockets);
    return 0;
}

static int host_flags(int flags) {
    int out = 0;
    if (flags & 0x80) out |= MSG_DONTWAIT;
    if (flags & 2) out |= MSG_PEEK;
    return out;
}

static long virtual_receive(dm_lan_sockets *sockets, int fd, void *data, unsigned long size,
                            int flags, void *address, unsigned *address_size) {
    int index = guest_index(fd);
    if (index < 0) return set_error(sockets, 9);
    pthread_mutex_lock(&sockets->lock);
    guest_socket *slot = &sockets->slots[index];
    if (!slot->used) {
        pthread_mutex_unlock(&sockets->lock);
        return set_error(sockets, 9);
    }
    if (!slot->head) {
        if (slot->type == SOCK_STREAM) {
            pthread_mutex_unlock(&sockets->lock);
            clear_error(sockets);
            return 0;
        }
        if (!slot->nonblocking) {
            struct timespec deadline;
            clock_gettime(CLOCK_REALTIME, &deadline);
            deadline.tv_sec += 5;
            while (!slot->head && slot->used && sockets->eglantine) {
                int result = pthread_cond_timedwait(&sockets->condition, &sockets->lock, &deadline);
                if (result == ETIMEDOUT) break;
            }
        }
        if (!slot->head) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 11);
        }
    }
    queued_packet *packet = slot->head;
    size_t copied = (size_t)size < packet->size ? (size_t)size : packet->size;
    if (copied) memcpy(data, packet->data, copied);
    if (address) {
        struct sockaddr_in from = {
            .sin_family = AF_INET,
            .sin_port = htons(packet->port),
            .sin_addr.s_addr = htonl(packet->ip),
        };
        write_address(address, address_size, &from);
    }
    int peek = (flags & HORIZON_MSG_PEEK) != 0;
    if (!peek) {
        slot->head = packet->next;
        if (!slot->head) slot->tail = NULL;
        slot->queue_count--;
        slot->queue_bytes -= packet->size + 64;
        free(packet);
    }
    pthread_mutex_unlock(&sockets->lock);
    clear_error(sockets);
    return (long)copied;
}

static int queue_echo_reply(dm_lan_sockets *sockets, guest_socket *slot,
                            uint32_t source, const void *data, size_t size) {
    if (slot->type != HORIZON_SOCK_RAW || size < 8 || size > 256) return 0;
    const uint8_t *request = data;
    if (request[0] != 8) return 0;   // ICMP echo request

    uint32_t destination = slot->local_ip;
    if (!destination) {
        uint32_t mask = 0;
        (void)dm_lan_interface(&destination, &mask);
    }

    uint8_t reply[20 + 256] = {0};
    uint8_t *icmp = reply + 20;
    memcpy(icmp, data, size);
    icmp[0] = 0;                     // echo reply
    icmp[2] = icmp[3] = 0;
    uint16_t checksum = ipv4_checksum(icmp, size);
    icmp[2] = (uint8_t)(checksum >> 8);
    icmp[3] = (uint8_t)checksum;

    // Horizon raw sockets return the IPv4 header with the ICMP payload.
    // Pia's network test expects the same on this path.
    size_t total = 20 + size;
    reply[0] = 0x45;
    reply[2] = (uint8_t)(total >> 8);
    reply[3] = (uint8_t)total;
    reply[8] = 64;
    reply[9] = IPPROTO_ICMP;
    reply[12] = (uint8_t)(source >> 24);
    reply[13] = (uint8_t)(source >> 16);
    reply[14] = (uint8_t)(source >> 8);
    reply[15] = (uint8_t)source;
    reply[16] = (uint8_t)(destination >> 24);
    reply[17] = (uint8_t)(destination >> 16);
    reply[18] = (uint8_t)(destination >> 8);
    reply[19] = (uint8_t)destination;
    checksum = ipv4_checksum(reply, 20);
    reply[10] = (uint8_t)(checksum >> 8);
    reply[11] = (uint8_t)checksum;

    queue_push(slot, source, 0, reply, total);
    pthread_cond_broadcast(&sockets->condition);
    return 1;
}

long dm_lan_sock_sendto(dm_lan_sockets *sockets, int fd, const void *data, unsigned long size,
                        int flags, const void *address, unsigned address_size) {
    if (socket_virtual(sockets, fd)) {
        (void)flags;
        int index = guest_index(fd);
        if (index < 0) return set_error(sockets, 9);
        struct sockaddr_in in;
        if (address && read_address(address, address_size, &in)) return set_error(sockets, 22);
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[index];
        if (!slot->used) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 9);
        }
        uint32_t local_ip = slot->local_ip;
        uint16_t local_port = slot->local_port;
        uint32_t room_ip = 0;
        if (dm_lan_interface(&room_ip, NULL) && room_ip) local_ip = room_ip;
        if (!local_port) {
            local_port = ephemeral_port();
            slot->local_port = local_port;
            slot->bound = 1;
        }
        if (!local_ip) {
            uint32_t mask = 0;
            (void)dm_lan_interface(&local_ip, &mask);
        }
        uint32_t remote_ip = address ? ntohl(in.sin_addr.s_addr) : slot->peer_ip;
        uint16_t remote_port = address ? ntohs(in.sin_port) : slot->peer_port;
        uint8_t protocol = (uint8_t)slot->protocol;
        int broadcast = room_broadcast(remote_ip);
        if (broadcast && !slot->broadcast) {
            pthread_mutex_unlock(&sockets->lock);
            return set_error(sockets, 22);
        }
        int local_echo = slot->type == HORIZON_SOCK_RAW &&
                         queue_echo_reply(sockets, slot, remote_ip, data, (size_t)size);
        dm_lan *lan = sockets->lan;
        pthread_mutex_unlock(&sockets->lock);
        if (local_echo) {
            clear_error(sockets);
            return (long)size;
        }
        if (!local_ip) return set_error(sockets, 115);
        if (!remote_ip) return set_error(sockets, 121);
        int sent = dm_lan_send_proxy(lan, local_ip, local_port, remote_ip, remote_port, protocol,
                                     broadcast, data, size);
        if (sent) {
            if (trace_enabled())
                fprintf(stderr, "[ldn] virtual send failed fd=%d protocol=%u local=%u.%u.%u.%u:%u remote=%u.%u.%u.%u:%u size=%lu room=%p error=%d\n",
                        fd, protocol, local_ip >> 24, (local_ip >> 16) & 255,
                        (local_ip >> 8) & 255, local_ip & 255, local_port,
                        remote_ip >> 24, (remote_ip >> 16) & 255,
                        (remote_ip >> 8) & 255, remote_ip & 255, remote_port, size,
                        (void *)lan, dm_lan_enabled() ? 0 : 50);
            return set_error(sockets, 105);
        }
        clear_error(sockets);
        return (long)size;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    struct sockaddr_in in;
    const struct sockaddr *to = NULL;
    socklen_t to_size = 0;
    if (address) {
        if (read_address(address, address_size, &in)) return set_error(sockets, 22);
        to = (const struct sockaddr *)&in;
        to_size = sizeof(in);
        int instance = dm_lan_test_instance();
        uint32_t remote = ntohl(in.sin_addr.s_addr);
        if (instance >= 0 && dm_lan_eglantine() &&
            (remote & 0xffff0000u) == 0xc0a80000u && remote != 0xc0a8ffffu) {
            pthread_mutex_lock(&sockets->lock);
            sockets->test_peer_ip[instance == 0 ? 1 : 0] = remote;
            pthread_mutex_unlock(&sockets->lock);
        }
    }
    uint32_t room_local_ip = 0, room_remote_ip = 0;
    uint16_t room_local_port = 0, room_remote_port = 0;
    int room_udp = 0, is_broadcast = 0, room_allowed = 1;
    dm_lan *room_lan = NULL;
    int room_index = guest_index(fd);
    if (room_index >= 0) {
        pthread_mutex_lock(&sockets->lock);
        guest_socket *slot = &sockets->slots[room_index];
        if (slot->used && slot->room_udp && slot->type == SOCK_DGRAM) {
            room_udp = 1;
            room_local_ip = slot->local_ip;
            room_local_port = slot->local_port;
            room_remote_ip = address ? ntohl(in.sin_addr.s_addr) : slot->peer_ip;
            room_remote_port = address ? ntohs(in.sin_port) : slot->peer_port;
            is_broadcast = room_broadcast(room_remote_ip);
            room_allowed = !is_broadcast || slot->broadcast;
            uint32_t fake_ip = 0;
            if (dm_lan_interface(&fake_ip, NULL) && fake_ip) room_local_ip = fake_ip;
            room_lan = sockets->lan;
        }
        pthread_mutex_unlock(&sockets->lock);
    }
    if (trace_enabled() && room_udp) {
        unsigned sequence = atomic_fetch_add(&g_eglantine_send_trace, 1);
        if (sequence < 64 || (sequence & 1023u) == 0) {
            fprintf(stderr,
                    "[ldn] Eglantine UDP send #%u fd=%d local=%u.%u.%u.%u:%u "
                    "remote=%u.%u.%u.%u:%u room=%d broadcast=%d size=%lu\n",
                    sequence, fd, room_local_ip >> 24, (room_local_ip >> 16) & 255,
                    (room_local_ip >> 8) & 255, room_local_ip & 255, room_local_port,
                    room_remote_ip >> 24, (room_remote_ip >> 16) & 255,
                    (room_remote_ip >> 8) & 255, room_remote_ip & 255, room_remote_port,
                    room_destination(room_remote_ip), is_broadcast, size);
        }
    }
    if (room_udp && room_destination(room_remote_ip)) {
        if (!room_allowed) return set_error(sockets, 22);
        if (!room_local_ip) {
            uint32_t mask = 0;
            (void)dm_lan_interface(&room_local_ip, &mask);
        }
        int failed = !room_local_ip ||
            dm_lan_send_proxy(room_lan, room_local_ip, room_local_port,
                              room_remote_ip, room_remote_port, 4,
                              is_broadcast, data, size);
        if (failed) {
            if (trace_enabled())
                fprintf(stderr, "[ldn] Eglantine UDP mirror failed fd=%d local=%u.%u.%u.%u:%u remote=%u.%u.%u.%u:%u size=%lu\n",
                        fd, room_local_ip >> 24, (room_local_ip >> 16) & 255,
                        (room_local_ip >> 8) & 255, room_local_ip & 255,
                        room_local_port, room_remote_ip >> 24,
                        (room_remote_ip >> 16) & 255,
                        (room_remote_ip >> 8) & 255, room_remote_ip & 255,
                        room_remote_port, size);
            return set_error(sockets, 105);
        }
        clear_error(sockets);
        return (long)size;
    }
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    if (raw) trace_raw_io("sendto", fd, size, address ? &in : NULL, data, size);
    uint8_t icmp_packet[256];
    const void *payload = data;
    if (raw && data && size >= 8 && size <= sizeof(icmp_packet) && ((const uint8_t *)data)[0] == 8) {
        int instance = dm_lan_test_instance();
        if (instance >= 0) {
            memcpy(icmp_packet, data, (size_t)size);
            uint16_t guest_id = (uint16_t)((uint16_t)icmp_packet[4] << 8 | icmp_packet[5]);
            uint16_t host_id = (uint16_t)(0x4d00u + (unsigned)instance);
            icmp_packet[4] = (uint8_t)(host_id >> 8);
            icmp_packet[5] = (uint8_t)host_id;
            icmp_packet[2] = 0;
            icmp_packet[3] = 0;
            uint16_t checksum = ipv4_checksum(icmp_packet, (size_t)size);
            icmp_packet[2] = (uint8_t)(checksum >> 8);
            icmp_packet[3] = (uint8_t)checksum;
            if (!set_icmp_ids(sockets, fd, guest_id, host_id)) return set_error(sockets, 9);
            payload = icmp_packet;
        }
    }
    struct sockaddr_in mapped[2];
    int count = address ? test_destinations(&in, raw, mapped) : 0;
    if (count && trace_enabled()) {
        for (int i = 0; i < count; i++)
            fprintf(stderr, "[ldn] single-Mac send fd=%d target=%s:%u\n", fd,
                    inet_ntoa(mapped[i].sin_addr), (unsigned)ntohs(mapped[i].sin_port));
    }
    ssize_t result = -1;
    if (count) {
        for (int i = 0; i < count; i++) {
            ssize_t sent = sendto(host, payload, size, host_flags(flags),
                                  (const struct sockaddr *)&mapped[i], sizeof(mapped[i]));
            if (sent >= 0 && result < 0) result = sent;
        }
    } else {
        result = sendto(host, payload, size, host_flags(flags), to, to_size);
    }
    if (result < 0) {
        if (raw) trace_raw_io("sendto-error", fd, -1, address ? &in : NULL, data, size);
        return host_error(sockets);
    }
    if (raw) trace_raw_io("sendto-done", fd, result, address ? &in : NULL, data, size);
    clear_error(sockets);
    return (long)result;
}

long dm_lan_sock_recvfrom(dm_lan_sockets *sockets, int fd, void *data, unsigned long size,
                          int flags, void *address, unsigned *address_size) {
    if (socket_virtual(sockets, fd))
        return virtual_receive(sockets, fd, data, size, flags, address, address_size);
    if (socket_room_pending(sockets, fd))
        return virtual_receive(sockets, fd, data, size, flags, address, address_size);
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    struct sockaddr_in from;
    socklen_t from_size = sizeof(from);
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    ssize_t result = -1;
    for (int attempt = 0; attempt < 64; attempt++) {
        from_size = sizeof(from);
        result = recvfrom(host, data, size, host_flags(flags),
                          address ? (struct sockaddr *)&from : NULL, address ? &from_size : NULL);
        if (result < 0 || !raw || raw_icmp_filter(sockets, fd, data, (size_t)result)) break;
    }
    if (result < 0) {
        if (socket_room_pending(sockets, fd))
            return virtual_receive(sockets, fd, data, size, flags, address, address_size);
        if (raw && errno != EAGAIN && errno != EWOULDBLOCK)
            trace_raw_io("recvfrom-error", fd, -1, NULL, NULL, 0);
        return host_error(sockets);
    }
    if (raw) {
        uint32_t source = 0;
        dm_lan_sock_normalize_icmp(data, (size_t)result, &source);
        rewrite_test_icmp_addresses(data, (size_t)result);
        if (address) {
            from.sin_family = AF_INET;
            from.sin_len = sizeof(from);
            from.sin_port = 0;
            if ((size_t)result >= 20 && ((const uint8_t *)data)[0] >> 4 == 4)
                memcpy(&from.sin_addr, (const uint8_t *)data + 12, sizeof(source));
            else
                memcpy(&from.sin_addr, &source, sizeof(source));
        }
    }
    if (!raw) rewrite_test_source(sockets, &from);
    if (address) write_address(address, address_size, &from);
    if (raw) trace_raw_io("recvfrom", fd, result, address ? &from : NULL, data, (size_t)result);
    clear_error(sockets);
    return (long)result;
}

typedef struct {
    void *name;
    uint32_t name_length;
    uint32_t padding0;
    void *iov;
    int32_t iov_length;
    uint32_t padding1;
    void *control;
    uint32_t control_length;
    int32_t flags;
} horizon_msghdr;

long dm_lan_sock_sendmsg(dm_lan_sockets *sockets, int fd, const void *message, int flags) {
    if (socket_virtual(sockets, fd) || socket_room_udp(sockets, fd)) {
        const horizon_msghdr *guest = message;
        if (!guest || guest->iov_length < 0) return set_error(sockets, 22);
        size_t total = 0;
        const struct iovec *iov = guest->iov;
        for (int32_t i = 0; i < guest->iov_length; i++) total += iov[i].iov_len;
        uint8_t *joined = malloc(total ? total : 1);
        if (!joined) return set_error(sockets, 12);
        size_t offset = 0;
        for (int32_t i = 0; i < guest->iov_length; i++) {
            if (iov[i].iov_len) memcpy(joined + offset, iov[i].iov_base, iov[i].iov_len);
            offset += iov[i].iov_len;
        }
        long result = dm_lan_sock_sendto(sockets, fd, joined, total, flags,
                                         guest->name, guest->name_length);
        free(joined);
        return result;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    const horizon_msghdr *guest = message;
    struct msghdr host_message;
    memset(&host_message, 0, sizeof(host_message));
    host_message.msg_name = guest->name;
    host_message.msg_namelen = guest->name_length;
    host_message.msg_iov = guest->iov;
    host_message.msg_iovlen = guest->iov_length;
    host_message.msg_control = guest->control;
    host_message.msg_controllen = guest->control_length;
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    if (raw && guest->iov && guest->iov_length > 0) {
        const struct iovec *iov = guest->iov;
        trace_raw_io("sendmsg", fd, (ssize_t)iov[0].iov_len, NULL, iov[0].iov_base, iov[0].iov_len);
    }
    ssize_t result = sendmsg(host, &host_message, host_flags(flags));
    if (result < 0) {
        if (raw) trace_raw_io("sendmsg-error", fd, -1, NULL, NULL, 0);
        return host_error(sockets);
    }
    if (raw) trace_raw_io("sendmsg-done", fd, result, NULL, NULL, 0);
    clear_error(sockets);
    return (long)result;
}

long dm_lan_sock_recvmsg(dm_lan_sockets *sockets, int fd, void *message, int flags) {
    if (socket_virtual(sockets, fd) || socket_room_pending(sockets, fd)) {
        horizon_msghdr *guest = message;
        if (!guest || guest->iov_length < 0) return set_error(sockets, 22);
        size_t total = 0;
        struct iovec *iov = guest->iov;
        for (int32_t i = 0; i < guest->iov_length; i++) total += iov[i].iov_len;
        uint8_t *joined = malloc(total ? total : 1);
        if (!joined) return set_error(sockets, 12);
        unsigned name_size = guest->name_length;
        long result = virtual_receive(sockets, fd, joined, total, flags, guest->name, &name_size);
        guest->name_length = name_size;
        guest->control_length = 0;
        guest->flags = 0;
        if (result >= 0) {
            size_t offset = 0, remaining = (size_t)result;
            for (int32_t i = 0; i < guest->iov_length && remaining; i++) {
                size_t copied = iov[i].iov_len < remaining ? iov[i].iov_len : remaining;
                if (copied) memcpy(iov[i].iov_base, joined + offset, copied);
                offset += copied;
                remaining -= copied;
            }
        }
        free(joined);
        return result;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    horizon_msghdr *guest = message;
    struct msghdr host_message;
    memset(&host_message, 0, sizeof(host_message));
    host_message.msg_name = guest->name;
    host_message.msg_namelen = guest->name_length;
    host_message.msg_iov = guest->iov;
    host_message.msg_iovlen = guest->iov_length;
    host_message.msg_control = guest->control;
    host_message.msg_controllen = guest->control_length;
    ssize_t result = recvmsg(host, &host_message, host_flags(flags));
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    if (result < 0) {
        if (raw && errno != EAGAIN && errno != EWOULDBLOCK)
            trace_raw_io("recvmsg-error", fd, -1, NULL, NULL, 0);
        return host_error(sockets);
    }
    if (raw && guest->iov && guest->iov_length > 0 &&
        (size_t)result <= ((const struct iovec *)guest->iov)[0].iov_len) {
        result = (ssize_t)dm_lan_sock_normalize_icmp(((struct iovec *)guest->iov)[0].iov_base,
                                                     (size_t)result, NULL);
        rewrite_test_icmp_addresses(((struct iovec *)guest->iov)[0].iov_base, (size_t)result);
    }
    guest->name_length = host_message.msg_namelen;
    guest->control_length = (uint32_t)host_message.msg_controllen;
    guest->flags = host_message.msg_flags;
    if (raw && guest->iov && guest->iov_length > 0) {
        const struct iovec *iov = guest->iov;
        trace_raw_io("recvmsg", fd, result, NULL, iov[0].iov_base, (size_t)result);
    }
    clear_error(sockets);
    return (long)result;
}

long dm_lan_sock_read(dm_lan_sockets *sockets, int fd, void *data, unsigned long size) {
    if (socket_virtual(sockets, fd))
        return virtual_receive(sockets, fd, data, size, 0, NULL, NULL);
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    ssize_t result = read(host, data, size);
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    if (result < 0) {
        if (raw && errno != EAGAIN && errno != EWOULDBLOCK)
            trace_raw_io("read-error", fd, -1, NULL, NULL, 0);
        return host_error(sockets);
    }
    if (raw) {
        result = (ssize_t)dm_lan_sock_normalize_icmp(data, (size_t)result, NULL);
        rewrite_test_icmp_addresses(data, (size_t)result);
    }
    if (raw) trace_raw_io("read", fd, result, NULL, data, (size_t)result);
    clear_error(sockets);
    return (long)result;
}

long dm_lan_sock_write(dm_lan_sockets *sockets, int fd, const void *data, unsigned long size) {
    if (socket_virtual(sockets, fd))
        return dm_lan_sock_sendto(sockets, fd, data, size, 0, NULL, 0);
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    ssize_t result = send(host, data, size, MSG_NOSIGNAL);
    int raw = guest_type(sockets, fd) == HORIZON_SOCK_RAW;
    if (raw) trace_raw_io("write", fd, result, NULL, data, size);
    if (result < 0) return host_error(sockets);
    clear_error(sockets);
    return (long)result;
}

int dm_lan_sock_shutdown(dm_lan_sockets *sockets, int fd, int how) {
    if (socket_virtual(sockets, fd)) {
        if (guest_index(fd) < 0) return set_error(sockets, 9);
        (void)how;
        clear_error(sockets);
        return 0;
    }
    int host = get_host(sockets, fd);
    if (host < 0) return -1;
    if (shutdown(host, how)) return host_error(sockets);
    clear_error(sockets);
    return 0;
}

int dm_lan_sock_poll(dm_lan_sockets *sockets, void *fds, uint64_t count, int timeout_ms) {
    if (!sockets || (!fds && count)) return set_error(sockets, 22);
    horizon_pollfd *guest = fds;
    if (virtual_enabled(sockets)) {
        struct pollfd *native = calloc(count ? count : 1, sizeof(*native));
        int *mapping = calloc(count ? count : 1, sizeof(*mapping));
        uint64_t *generations =
            calloc(count ? count : 1, sizeof(*generations));
        if (!native || !mapping || !generations) {
            free(native);
            free(mapping);
            free(generations);
            return set_error(sockets, 105);
        }
        struct timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        int wait_ms = timeout_ms < 0 ? 10000 : timeout_ms;
        deadline.tv_sec += wait_ms / 1000;
        deadline.tv_nsec += (long)(wait_ms % 1000) * 1000000L;
        if (deadline.tv_nsec >= 1000000000L) {
            deadline.tv_sec++;
            deadline.tv_nsec -= 1000000000L;
        }
        for (;;) {
            int ready = 0, native_count = 0;
            pthread_mutex_lock(&sockets->lock);
            expire_retired_locked(sockets);
            for (uint64_t i = 0; i < count; i++) {
                guest[i].revents = 0;
                int index = guest_index(guest[i].fd);
                if (index < 0 || !sockets->slots[index].used) {
                    guest[i].revents = HORIZON_POLLNVAL;
                    ready++;
                    continue;
                }
                guest_socket *slot = &sockets->slots[index];
                if (slot->virtual) {
                    if ((slot->head || slot->type == SOCK_STREAM) &&
                        (guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM)))
                        guest[i].revents |= guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM);
                    if (guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM))
                        guest[i].revents |= guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM);
                } else if (slot->host >= 0) {
                    if (slot->room_udp && slot->head &&
                        (guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM)))
                        guest[i].revents |= guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM);
                    native[native_count].fd = slot->host;
                    native[native_count].events = 0;
                    if (guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM))
                        native[native_count].events |= POLLIN;
                    if (guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM))
                        native[native_count].events |= POLLOUT;
                    mapping[native_count] = (int)i;
                    generations[native_count] = slot->generation;
                    native_count++;
                } else {
                    guest[i].revents = HORIZON_POLLNVAL;
                }
                if (guest[i].revents) ready++;
            }
            if (ready || timeout_ms == 0) {
                pthread_mutex_unlock(&sockets->lock);
                free(native);
                free(mapping);
                free(generations);
                clear_error(sockets);
                return ready;
            }
            struct timespec now;
            clock_gettime(CLOCK_REALTIME, &now);
            if (now.tv_sec > deadline.tv_sec ||
                (now.tv_sec == deadline.tv_sec && now.tv_nsec >= deadline.tv_nsec)) {
                pthread_mutex_unlock(&sockets->lock);
                free(native);
                free(mapping);
                free(generations);
                clear_error(sockets);
                return 0;
            }
            int chunk = 100;
            long remaining_ms = (deadline.tv_sec - now.tv_sec) * 1000L +
                                (deadline.tv_nsec - now.tv_nsec) / 1000000L;
            if (remaining_ms < chunk) chunk = remaining_ms > 0 ? (int)remaining_ms : 0;
            pthread_mutex_unlock(&sockets->lock);
            int changed = poll(native, (nfds_t)native_count, chunk);
            if (changed < 0) {
                free(native);
                free(mapping);
                free(generations);
                return host_error(sockets);
            }
            if (changed > 0) {
                pthread_mutex_lock(&sockets->lock);
                for (int j = 0; j < native_count; j++) {
                    int i = mapping[j];
                    int index = guest_index(guest[i].fd);
                    if (index < 0 || !sockets->slots[index].used ||
                        sockets->slots[index].generation != generations[j]) {
                        guest[i].revents |= HORIZON_POLLNVAL;
                        continue;
                    }
                    int revents = native[j].revents;
                    if (revents & POLLIN)
                        guest[i].revents |= guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM);
                    if (revents & POLLOUT)
                        guest[i].revents |= guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM);
                    if (revents & POLLERR) guest[i].revents |= HORIZON_POLLERR;
                    if (revents & POLLHUP) guest[i].revents |= HORIZON_POLLHUP;
                    if (revents & POLLNVAL) guest[i].revents |= HORIZON_POLLNVAL;
                }
                pthread_mutex_unlock(&sockets->lock);
                int total = 0;
                for (uint64_t i = 0; i < count; i++) total += guest[i].revents != 0;
                free(native);
                free(mapping);
                free(generations);
                clear_error(sockets);
                return total;
            }
        }
    }
    struct pollfd *host = calloc(count ? count : 1, sizeof(*host));
    int *indexes = calloc(count ? count : 1, sizeof(*indexes));
    uint64_t *generations =
        calloc(count ? count : 1, sizeof(*generations));
    if (!host || !indexes || !generations) {
        free(host);
        free(indexes);
        free(generations);
        return set_error(sockets, 105);
    }
    for (uint64_t i = 0; i < count; i++) {
        guest[i].revents = 0;
        indexes[i] = guest_index(guest[i].fd);
        pthread_mutex_lock(&sockets->lock);
        expire_retired_locked(sockets);
        if (indexes[i] >= 0 && sockets->slots[indexes[i]].used &&
            sockets->slots[indexes[i]].host >= 0) {
            host[i].fd = sockets->slots[indexes[i]].host;
            generations[i] = sockets->slots[indexes[i]].generation;
        } else {
            host[i].fd = -1;
        }
        pthread_mutex_unlock(&sockets->lock);
        host[i].events = 0;
        if (guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM)) host[i].events |= POLLIN;
        if (guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM)) host[i].events |= POLLOUT;
    }
    int result = poll(host, count, timeout_ms);
    if (result < 0) {
        free(host);
        free(indexes);
        free(generations);
        return host_error(sockets);
    }
    int ready = 0;
    for (uint64_t i = 0; i < count; i++) {
        int revents = host[i].revents;
        int current = guest_index(guest[i].fd);
        pthread_mutex_lock(&sockets->lock);
        int valid = current >= 0 && sockets->slots[current].used &&
                    sockets->slots[current].generation == generations[i];
        pthread_mutex_unlock(&sockets->lock);
        if (!valid) {
            guest[i].revents = HORIZON_POLLNVAL;
            ready++;
            continue;
        }
        if (revents && guest_type(sockets, guest[i].fd) == HORIZON_SOCK_RAW) {
            fprintf(stderr, "[ldn] raw poll fd=%d requested=%#x host-revents=%#x timeout=%d\n",
                    guest[i].fd, (unsigned)(uint16_t)guest[i].events, (unsigned)revents, timeout_ms);
        }
        if (revents & POLLIN) guest[i].revents |= guest[i].events & (HORIZON_POLLIN | HORIZON_POLLRDNORM);
        if (revents & POLLOUT) guest[i].revents |= guest[i].events & (HORIZON_POLLOUT | HORIZON_POLLWRNORM);
        if (revents & POLLERR) guest[i].revents |= HORIZON_POLLERR;
        if (revents & POLLHUP) guest[i].revents |= HORIZON_POLLHUP;
        if (revents & POLLNVAL || indexes[i] < 0) guest[i].revents |= HORIZON_POLLNVAL;
        if (guest[i].revents) ready++;
    }
    free(host);
    free(indexes);
    free(generations);
    clear_error(sockets);
    return ready;
}

int dm_lan_sock_select(dm_lan_sockets *sockets, int nfds, uint64_t *read_set, uint64_t *write_set,
                       uint64_t *error_set, const int64_t *timeout) {
    if (!sockets || nfds < 0) return set_error(sockets, 22);
    if (nfds > 1024) nfds = 1024;
    horizon_pollfd fds[GUEST_FD_MAX];
    int guest_fds[GUEST_FD_MAX];
    int count = 0;
    for (int fd = GUEST_FD_BASE; fd < GUEST_FD_BASE + GUEST_FD_MAX && fd < nfds; fd++) {
        int events = 0;
        if (read_set && (read_set[fd >> 6] >> (fd & 63) & 1)) events |= HORIZON_POLLIN;
        if (write_set && (write_set[fd >> 6] >> (fd & 63) & 1)) events |= HORIZON_POLLOUT;
        if (error_set && (error_set[fd >> 6] >> (fd & 63) & 1)) events |= HORIZON_POLLERR;
        if (events) {
            guest_fds[count] = fd;
            fds[count++] = (horizon_pollfd){.fd = fd, .events = (int16_t)events};
        }
    }
    int64_t milliseconds = timeout ? timeout[0] * 1000 + timeout[1] / 1000 : -1;
    if (milliseconds > INT32_MAX) milliseconds = INT32_MAX;
    int ready = dm_lan_sock_poll(sockets, fds, (uint64_t)count, (int)milliseconds);
    if (ready < 0) return -1;
    if (read_set) memset(read_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    if (write_set) memset(write_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    if (error_set) memset(error_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    int total = 0;
    for (int i = 0; i < count; i++) {
        int fd = guest_fds[i];
        if (fds[i].revents & (HORIZON_POLLIN | HORIZON_POLLRDNORM) && read_set) {
            read_set[fd >> 6] |= 1ull << (fd & 63);
            total++;
        }
        if (fds[i].revents & (HORIZON_POLLOUT | HORIZON_POLLWRNORM) && write_set) {
            write_set[fd >> 6] |= 1ull << (fd & 63);
            total++;
        }
        if (fds[i].revents & (HORIZON_POLLERR | HORIZON_POLLHUP | HORIZON_POLLNVAL) && error_set) {
            error_set[fd >> 6] |= 1ull << (fd & 63);
            total++;
        }
    }
    return total;
}
