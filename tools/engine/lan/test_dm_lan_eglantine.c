#include "dm_lan.h"
#include "dm_lan_socket.h"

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
    ID_PROXY_PACKET = 5,
};

typedef struct {
    uint8_t data[4096];
    size_t size;
} builder;

typedef struct {
    ENetHost *host;
    ENetPeer *peer;
    atomic_int running;
    atomic_int udp_ports;
    atomic_int icmp;
    atomic_int broadcast;
} server_state;

static void put(builder *b, const void *data, size_t size) {
    assert(b->size + size <= sizeof b->data);
    memcpy(b->data + b->size, data, size);
    b->size += size;
}

static void put_u8(builder *b, uint8_t value) { put(b, &value, 1); }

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

static void send_builder(ENetPeer *peer, builder *b) {
    ENetPacket *packet = enet_packet_create(b->data, b->size, ENET_PACKET_FLAG_RELIABLE);
    assert(packet && enet_peer_send(peer, 0, packet) == 0);
}

static void send_proxy(ENetPeer *peer, uint16_t port, uint8_t protocol, uint8_t broadcast,
                       const uint8_t *data, size_t size) {
    builder b = {0};
    put_u8(&b, ID_PROXY_PACKET);
    put_u8(&b, 1);
    put_ip(&b, 0xc0a80101u);
    put_u16(&b, port);
    put_u8(&b, 1);
    put_ip(&b, 0xc0a80102u);
    put_u16(&b, protocol == 2 ? 0 : port);
    put_u8(&b, protocol);
    put_u8(&b, broadcast);
    put_blob(&b, data, size);
    send_builder(peer, &b);
}

static size_t decompress_proxy(const uint8_t *data, size_t size, uint8_t *output,
                               size_t capacity) {
    size_t content_size = ZSTD_getFrameContentSize(data, size);
    assert(content_size != ZSTD_CONTENTSIZE_ERROR &&
           content_size != ZSTD_CONTENTSIZE_UNKNOWN && content_size <= capacity);
    size_t got = ZSTD_decompress(output, capacity, data, size);
    assert(!ZSTD_isError(got));
    return got;
}

static void *server_main(void *argument) {
    server_state *state = argument;
    while (atomic_load(&state->running)) {
        ENetEvent event;
        int result = enet_host_service(state->host, &event, 20);
        if (result <= 0) continue;
        if (event.type == ENET_EVENT_TYPE_CONNECT) {
            state->peer = event.peer;
            builder room = {0};
            put_u8(&room, ID_ROOM_INFORMATION);
            send_builder(state->peer, &room);
            enet_host_flush(state->host);
        } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            const uint8_t *data = event.packet->data;
            size_t size = event.packet->dataLength;
            if (size > 0 && data[0] == ID_JOIN_REQUEST) {
                builder reply = {0};
                put_u8(&reply, ID_JOIN_SUCCESS);
                put_ip(&reply, 0xc0a80102u);
                send_builder(state->peer, &reply);
                builder room = {0};
                put_u8(&room, ID_ROOM_INFORMATION);
                send_builder(state->peer, &room);
                enet_host_flush(state->host);
            } else if (size > 0 && data[0] == ID_PROXY_PACKET) {
                size_t offset = 1 + 1 + 4 + 2 + 1 + 4 + 2;
                assert(offset + 2 + 4 <= size);
                uint32_t local_ip_wire;
                memcpy(&local_ip_wire, data + 2, sizeof local_ip_wire);
                assert(ntohl(local_ip_wire) == 0xc0a80102u);
                uint8_t protocol = data[offset];
                uint8_t broadcast = data[offset + 1];
                offset += 2;
                uint32_t payload_size;
                memcpy(&payload_size, data + offset, sizeof payload_size);
                payload_size = ntohl(payload_size);
                offset += 4;
                assert(offset + payload_size <= size);
                uint8_t decoded[4096];
                const uint8_t *output = decoded;
                size_t got = decompress_proxy(data + offset, payload_size, decoded, sizeof decoded);
                if (protocol == 4) {
                    assert(got == 4 && !memcmp(output, "ping", 4));
                    uint16_t local_port = (uint16_t)((uint16_t)data[6] << 8 | data[7]);
                    unsigned bit = local_port == 12345 ? 1u :
                                   local_port == 35000 ? 2u :
                                   local_port == 49152 ? 4u :
                                   local_port == 23456 ? 8u : 0u;
                    assert(bit);
                    atomic_fetch_or(&state->udp_ports, bit);
                    if (broadcast) atomic_store(&state->broadcast, 1);
                    send_proxy(state->peer, local_port, protocol, broadcast, output, got);
                } else if (protocol == 2) {
                    assert(got == 8 && output[0] == 8);
                    atomic_store(&state->icmp, 1);
                    send_proxy(state->peer, 0, protocol, 0, output, got);
                }
                enet_host_flush(state->host);
            }
            enet_packet_destroy(event.packet);
        } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
            state->peer = NULL;
        }
    }
    return NULL;
}

int main(void) {
    assert(enet_initialize() == 0);
    ENetAddress address = {.port = 0};
    assert(enet_address_set_host(&address, "127.0.0.1") == 0);
    server_state server = {0};
    server.host = enet_host_create(&address, 4, 1, 0, 0);
    assert(server.host);
    server.host->mtu = 1200;
    atomic_init(&server.running, 1);
    pthread_t thread;
    assert(pthread_create(&thread, NULL, server_main, &server) == 0);

    char port[16];
    snprintf(port, sizeof port, "%u", (unsigned)server.host->address.port);
    setenv("DM_LAN_MODE", "eglantine", 1);
    setenv("DM_EGLANTINE_HOST", "127.0.0.1", 1);
    setenv("DM_EGLANTINE_PORT", port, 1);
    setenv("DM_EGLANTINE_NICKNAME", "IT_K", 1);
    setenv("DM_LDN_TRACE", "1", 1);

    dm_lan *lan = dm_lan_create(NULL, NULL, NULL);
    assert(lan);
    dm_lan_sockets *sockets = dm_lan_sockets_create();
    assert(sockets);
    assert(dm_lan_sockets_use_lan(sockets, lan) == 1);

    uint8_t data[32];
    uint8_t from[16];
    static const uint16_t udp_ports[] = {12345, 35000, 49152, 23456};
    uint8_t target[16] = {16, AF_INET};
    uint32_t remote_ip = htonl(0xc0a8ffffu);
    memcpy(target + 4, &remote_ip, 4);
    for (size_t i = 0; i < sizeof udp_ports / sizeof udp_ports[0]; i++) {
        int udp = dm_lan_sock_socket(sockets, AF_INET, SOCK_DGRAM, 0);
        assert(udp >= 0);
        uint32_t reuse = 1;
        assert(dm_lan_sock_setopt(sockets, udp, 0xffff, 0x200, &reuse, sizeof reuse) == 0);
        uint32_t enabled = 1;
        assert(dm_lan_sock_setopt(sockets, udp, 0xffff, 0x20, &enabled, sizeof enabled) == 0);
        uint8_t local[16] = {16, AF_INET};
        uint16_t port = htons(udp_ports[i]);
        memcpy(local + 2, &port, 2);
        if (i % 2) {
            uint32_t own_fake_ip = htonl(0xc0a80102u);
            memcpy(local + 4, &own_fake_ip, 4);
        }
        memcpy(target + 2, &port, 2);
        assert(dm_lan_sock_bind(sockets, udp, local, sizeof local) == 0);
        uint8_t bound[16];
        unsigned bound_size = sizeof bound;
        assert(dm_lan_sock_name(sockets, udp, bound, &bound_size, 0) == 0);
        uint16_t bound_port;
        uint32_t bound_ip;
        memcpy(&bound_port, bound + 2, 2);
        memcpy(&bound_ip, bound + 4, 4);
        assert(ntohs(bound_port) == udp_ports[i]);
        if (i % 2) assert(ntohl(bound_ip) == 0xc0a80102u);
        assert(dm_lan_sock_sendto(sockets, udp, "ping", 4, 0, target, sizeof target) == 4);

        unsigned from_size = sizeof from;
        int ready = -1;
        for (int attempt = 0; attempt < 100 && ready <= 0; attempt++) {
            int64_t timeout[2] = {0, 10000000};
            uint64_t read_set[16] = {0}, write_set[16] = {0}, error_set[16] = {0};
            read_set[udp >> 6] |= 1ull << (udp & 63);
            ready = dm_lan_sock_select(sockets, udp + 1, read_set, write_set, error_set, timeout);
        }
        assert(ready == 1);
        long got = dm_lan_sock_recvfrom(sockets, udp, data, sizeof data, 0, from, &from_size);
        assert(got == 4 && !memcmp(data, "ping", 4));
        assert(dm_lan_sock_close(sockets, udp) == 0);
    }
    assert(atomic_load(&server.udp_ports) == 15);
    assert(atomic_load(&server.broadcast));
    remote_ip = htonl(0xc0a80101u);
    memcpy(target + 4, &remote_ip, 4);

    int icmp = dm_lan_sock_socket(sockets, AF_INET, 3, 1);
    assert(icmp >= 0);
    uint8_t icmp_local[16] = {16, AF_INET};
    assert(dm_lan_sock_bind(sockets, icmp, icmp_local, sizeof icmp_local) == 0);
    uint8_t echo[8] = {8, 0, 0, 0, 0x12, 0x34, 0, 1};
    assert(dm_lan_sock_sendto(sockets, icmp, echo, sizeof echo, 0, target, sizeof target) == 8);
    unsigned from_size = sizeof from;
    int ready = -1;
    for (int i = 0; i < 100 && ready <= 0; i++) {
        int64_t timeout[2] = {0, 10000000};
        uint64_t read_set[16] = {0}, write_set[16] = {0}, error_set[16] = {0};
        read_set[icmp >> 6] |= 1ull << (icmp & 63);
        ready = dm_lan_sock_select(sockets, icmp + 1, read_set, write_set, error_set, timeout);
    }
    assert(ready == 1);
    from_size = sizeof from;
    long got = dm_lan_sock_recvfrom(sockets, icmp, data, sizeof data, 0, from, &from_size);
    assert(got == 28 && data[0] == 0x45 && data[9] == IPPROTO_ICMP);
    assert(data[20] == 0 && data[24] == 0x12 && data[25] == 0x34);

    uint8_t gateway[16] = {16, AF_INET};
    uint32_t gateway_ip = htonl(0x01010101u);
    memcpy(gateway + 4, &gateway_ip, 4);
    uint8_t gateway_echo[8] = {8, 0, 0, 0, 0x56, 0x78, 0, 2};
    assert(dm_lan_sock_sendto(sockets, icmp, gateway_echo, sizeof gateway_echo,
                              0, gateway, sizeof gateway) == 8);
    ready = -1;
    for (int i = 0; i < 20 && ready <= 0; i++) {
        int64_t timeout[2] = {0, 10000000};
        uint64_t read_set[16] = {0}, write_set[16] = {0}, error_set[16] = {0};
        read_set[icmp >> 6] |= 1ull << (icmp & 63);
        ready = dm_lan_sock_select(sockets, icmp + 1, read_set, write_set, error_set, timeout);
    }
    assert(ready == 1);
    from_size = sizeof from;
    got = dm_lan_sock_recvfrom(sockets, icmp, data, sizeof data, 0, from, &from_size);
    assert(got == 28 && data[0] == 0x45 && data[9] == IPPROTO_ICMP);
    assert(data[20] == 0 && data[24] == 0x56 && data[25] == 0x78);

    assert(dm_lan_sock_close(sockets, icmp) == 0);
    dm_lan_sockets_destroy(sockets);
    dm_lan_destroy(lan);

    unsetenv("DM_LAN_MODE");
    unsetenv("DM_EGLANTINE_HOST");
    unsetenv("DM_EGLANTINE_PORT");
    unsetenv("DM_EGLANTINE_NICKNAME");
    unsetenv("DM_LDN_TRACE");
    atomic_store(&server.running, 0);
    pthread_join(thread, NULL);
    enet_host_destroy(server.host);
    enet_deinitialize();
    puts("ok dm_lan_eglantine");
    return 0;
}
