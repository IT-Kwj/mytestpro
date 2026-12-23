#include "dm_lan.h"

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

enum {
    ID_JOIN_REQUEST = 1,
    ID_JOIN_SUCCESS = 2,
    ID_ROOM_INFORMATION = 3,
    ID_LDN_PACKET = 6,
};

typedef struct {
    ENetHost *host;
    ENetPeer *peers[2];
    uint32_t ips[2];
    int count;
    atomic_int running;
} server_state;

typedef struct {
    uint8_t data[4096];
    size_t size;
} builder;

static void put(builder *b, const void *data, size_t size) {
    assert(b->size + size <= sizeof b->data);
    memcpy(b->data + b->size, data, size);
    b->size += size;
}

static void put_u8(builder *b, uint8_t value) { put(b, &value, 1); }

static void put_ip(builder *b, uint32_t ip) {
    uint8_t bytes[4] = {
        (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip,
    };
    put(b, bytes, sizeof bytes);
}

static void send_builder(ENetPeer *peer, builder *b) {
    ENetPacket *packet = enet_packet_create(b->data, b->size, ENET_PACKET_FLAG_RELIABLE);
    assert(packet && enet_peer_send(peer, 0, packet) == 0);
}

static void send_success(server_state *state, ENetPeer *peer, uint32_t ip) {
    builder b = {0};
    put_u8(&b, ID_JOIN_SUCCESS);
    put_ip(&b, ip);
    send_builder(peer, &b);
    enet_host_flush(state->host);
}

static int peer_index(server_state *state, ENetPeer *peer) {
    for (int i = 0; i < state->count; i++)
        if (state->peers[i] == peer) return i;
    return -1;
}

static uint32_t packet_ip(const uint8_t *data) {
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] << 8) | data[3];
}

static void relay_ldn(server_state *state, ENetPeer *sender, const uint8_t *data, size_t size) {
    if (size < 15 || data[0] != ID_LDN_PACKET) return;
    uint8_t broadcast = data[10];
    uint32_t remote = packet_ip(data + 6);
    int sender_index = peer_index(state, sender);
    assert(sender_index >= 0);
    ENetPacket *packet = enet_packet_create(data, size, ENET_PACKET_FLAG_RELIABLE);
    assert(packet);
    int sent = 0;
    for (int i = 0; i < state->count; i++) {
        if (state->peers[i] == sender) continue;
        if (broadcast || state->ips[i] == remote) {
            assert(enet_peer_send(state->peers[i], 0, packet) == 0);
            sent = 1;
        }
    }
    if (!sent) enet_packet_destroy(packet);
    enet_host_flush(state->host);
}

static void *server_main(void *argument) {
    server_state *state = argument;
    while (atomic_load(&state->running)) {
        ENetEvent event;
        int result = enet_host_service(state->host, &event, 20);
        if (result <= 0) continue;
        if (event.type == ENET_EVENT_TYPE_CONNECT) {
            int index = state->count++;
            assert(index < 2);
            state->peers[index] = event.peer;
            state->ips[index] = 0xc0a80110u + (uint32_t)index;
            builder info = {0};
            put_u8(&info, ID_ROOM_INFORMATION);
            send_builder(event.peer, &info);
            enet_host_flush(state->host);
        } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            const uint8_t *data = event.packet->data;
            if (event.packet->dataLength && data[0] == ID_JOIN_REQUEST) {
                int index = peer_index(state, event.peer);
                assert(index >= 0);
                send_success(state, event.peer, state->ips[index]);
            } else if (event.packet->dataLength && data[0] == ID_LDN_PACKET) {
                relay_ldn(state, event.peer, data, event.packet->dataLength);
            }
            enet_packet_destroy(event.packet);
        } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
            int index = peer_index(state, event.peer);
            if (index >= 0) {
                for (int i = index + 1; i < state->count; i++) {
                    state->peers[i - 1] = state->peers[i];
                    state->ips[i - 1] = state->ips[i];
                }
                state->count--;
            }
        }
    }
    return NULL;
}

static uint8_t network_config[DM_LAN_NETCFG_SIZE];
static uint8_t security_config[DM_LAN_SECCONF_SIZE];
static uint8_t user_config[DM_LAN_USERCONF_SIZE];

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

    dm_lan *host = dm_lan_create(NULL, NULL, NULL);
    dm_lan *guest = dm_lan_create(NULL, NULL, NULL);
    assert(host && guest);
    assert(dm_lan_open_access_point(host) == 0);
    assert(dm_lan_open_station(guest) == 0);

    memset(network_config, 0, sizeof network_config);
    network_config[18] = 8;
    memset(security_config, 0, sizeof security_config);
    security_config[0] = 1;
    memset(user_config, 0, sizeof user_config);
    memcpy(user_config, "Host", 4);
    assert(dm_lan_create_network(host, network_config, security_config, NULL,
                                 user_config, 1) == 0);

    uint8_t found[DM_LAN_INFO_SIZE];
    int count = 0;
    assert(dm_lan_scan(guest, found, &count, 1, NULL) == 0);
    assert(count == 1);

    memset(user_config, 0, sizeof user_config);
    memcpy(user_config, "Guest", 5);
    assert(dm_lan_connect(guest, found, user_config, 1) == 0);
    assert(dm_lan_state(guest) == DM_LAN_STA_CONNECTED);

    uint8_t host_info[DM_LAN_INFO_SIZE];
    for (int i = 0; i < 30; i++) {
        assert(dm_lan_network_info(host, host_info) == 0);
        if (host_info[0x67] == 2) break;
        usleep(20000);
    }
    uint8_t guest_info[DM_LAN_INFO_SIZE];
    assert(dm_lan_network_info(guest, guest_info) == 0);
    assert(host_info[0x67] == 2);
    assert(guest_info[0x67] == 2);

    assert(dm_lan_disconnect(guest) == 0);
    for (int i = 0; i < 30 && host_info[0x67] != 1; i++) {
        usleep(20000);
        assert(dm_lan_network_info(host, host_info) == 0);
    }
    assert(host_info[0x67] == 1);
    assert(dm_lan_destroy_network(host) == 0);

    dm_lan_destroy(guest);
    dm_lan_destroy(host);
    unsetenv("DM_LAN_MODE");
    unsetenv("DM_EGLANTINE_HOST");
    unsetenv("DM_EGLANTINE_PORT");
    unsetenv("DM_EGLANTINE_NICKNAME");
    unsetenv("DM_LDN_TRACE");
    atomic_store(&server.running, 0);
    pthread_join(thread, NULL);
    enet_host_destroy(server.host);
    enet_deinitialize();
    puts("ok dm_lan_eglantine_room");
    return 0;
}
