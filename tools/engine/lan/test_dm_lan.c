#include "dm_lan.h"
#include "dm_lan_config.h"

#include <arpa/inet.h>
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#pragma pack(push, 1)
typedef struct {
    uint64_t local_communication_id;
    uint8_t unknown0[2];
    uint16_t scene_id;
    uint8_t unknown1[4];
} test_intent;

typedef struct {
    uint64_t high;
    uint64_t low;
} test_session;

typedef struct {
    test_intent intent;
    uint16_t channel;
    uint8_t node_count_max;
    uint8_t unknown0;
    uint16_t ldn_version;
    uint8_t unknown1[10];
} test_network_config;

typedef struct {
    uint16_t security_mode;
    uint16_t passphrase_size;
    uint8_t passphrase[64];
} test_security_config;

typedef struct {
    test_intent intent;
    test_session session;
} test_network_id;

typedef struct {
    uint8_t random[16];
    test_session session;
} test_security_parameter;

typedef struct {
    char user_name[33];
    uint8_t unknown[15];
} test_user_config;
#pragma pack(pop)

_Static_assert(sizeof(test_network_config) == DM_LAN_NETCFG_SIZE, "test network config");
_Static_assert(sizeof(test_security_config) == DM_LAN_SECCONF_SIZE, "test security config");
_Static_assert(sizeof(test_security_parameter) == DM_LAN_SECPARAM_SIZE, "test security parameter");
_Static_assert(sizeof(test_user_config) == DM_LAN_USERCONF_SIZE, "test user config");

static atomic_int changes;

static void changed(void *opaque) {
    (void)opaque;
    atomic_fetch_add(&changes, 1);
}

static void wait_state(dm_lan *lan, int wanted) {
    for (int i = 0; i < 40 && dm_lan_state(lan) != wanted; i++) usleep(50000);
    assert(dm_lan_state(lan) == wanted);
}

static uint8_t node_count(const uint8_t info[DM_LAN_INFO_SIZE]) {
    return info[0x67];
}

static size_t compress_zero_run(const uint8_t *source, size_t source_size,
                                uint8_t *output, size_t output_capacity) {
    size_t in = 0, out = 0;
    while (in < source_size) {
        uint8_t byte = source[in++];
        if (out >= output_capacity) return 0;
        output[out++] = byte;
        if (byte) continue;
        uint8_t run = 0;
        while (in < source_size && source[in] == 0 && run < 255) {
            run++;
            in++;
        }
        if (out >= output_capacity) return 0;
        output[out++] = run;
    }
    return out;
}

static int read_exact(int fd, uint8_t *data, size_t size) {
    while (size) {
        ssize_t got = recv(fd, data, size, 0);
        if (got <= 0) return 0;
        data += got;
        size -= (size_t)got;
    }
    return 1;
}

static int compressed_station_join(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return 0;
    struct timeval timeout = {.tv_sec = 3, .tv_usec = 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(0x7f000001u),
    };
    if (connect(fd, (struct sockaddr *)&address, sizeof address)) {
        close(fd);
        return 0;
    }
    uint8_t node[DM_LAN_NODE_SIZE] = {0};
    node[0] = 127;
    node[3] = 2;
    memcpy(node + 8, "Compressed", 10);
    uint8_t compressed[DM_LAN_NODE_SIZE];
    size_t compressed_size = compress_zero_run(node, sizeof node, compressed, sizeof compressed);
    assert(compressed_size && compressed_size < sizeof node);
    uint8_t frame[sizeof compressed + 12] = {0};
    frame[0] = 0x00;
    frame[1] = 0x14;
    frame[2] = 0x45;
    frame[3] = 0x11;
    frame[4] = 2;
    frame[5] = 1;
    frame[6] = (uint8_t)compressed_size;
    frame[7] = (uint8_t)(compressed_size >> 8);
    frame[8] = (uint8_t)sizeof node;
    frame[9] = (uint8_t)(sizeof node >> 8);
    memcpy(frame + 12, compressed, compressed_size);
    if (send(fd, frame, 12 + compressed_size, 0) != (ssize_t)(12 + compressed_size)) {
        close(fd);
        return 0;
    }
    uint8_t header[12];
    int ok = read_exact(fd, header, sizeof header) &&
             header[0] == 0x00 && header[1] == 0x14 && header[2] == 0x45 && header[3] == 0x11 &&
             header[4] == 3 && header[5] == 0 &&
             header[6] == (uint8_t)DM_LAN_INFO_SIZE && header[7] == (uint8_t)(DM_LAN_INFO_SIZE >> 8);
    uint8_t body[DM_LAN_INFO_SIZE];
    if (ok) ok = read_exact(fd, body, sizeof body);
    close(fd);
    return ok;
}

static void test_direct_mode_override(void) {
    char root[] = "/tmp/dm-lan-config-XXXXXX";
    assert(mkdtemp(root));
    char path[512];
    assert(snprintf(path, sizeof path, "%s/lan-room.env", root) < (int)sizeof path);
    FILE *file = fopen(path, "w");
    assert(file);
    assert(fputs("mode=eglantine\nhost=203.0.113.10\nport=24872\n", file) >= 0);
    assert(fclose(file) == 0);
    setenv("DM_ROOT", root, 1);
    unsetenv("DM_LAN_MODE");
    assert(dm_lan_config_mode() == DM_LAN_MODE_EGLANTINE);
    setenv("DM_LAN_MODE", "lan", 1);
    assert(dm_lan_config_mode() == DM_LAN_MODE_DIRECT);
    setenv("DM_LAN_MODE", "direct", 1);
    assert(dm_lan_config_mode() == DM_LAN_MODE_DIRECT);
    setenv("DM_LAN_MODE", "eglantine", 1);
    assert(dm_lan_config_mode() == DM_LAN_MODE_EGLANTINE);
    unsetenv("DM_LAN_MODE");
    unsetenv("DM_ROOT");
    assert(unlink(path) == 0);
    assert(rmdir(root) == 0);
}

static void test_ip_override(void) {
    char root[] = "/tmp/dm-lan-ip-XXXXXX";
    assert(mkdtemp(root));
    char path[512];
    assert(snprintf(path, sizeof path, "%s/lan-room.env", root) < (int)sizeof path);
    FILE *file = fopen(path, "w");
    assert(file);
    assert(fputs("mode=lan\nip=192.0.2.7/24\nnickname=Tester\n", file) >= 0);
    assert(fclose(file) == 0);
    setenv("DM_ROOT", root, 1);
    unsetenv("DM_LAN_IP");
    unsetenv("DM_LAN_MODE");
    dm_lan_room_config config;
    dm_lan_load_room_config(&config);
    assert(config.mode == DM_LAN_MODE_DIRECT);
    assert(!strcmp(config.local_ip, "192.0.2.7/24"));
    assert(!strcmp(config.nickname, "Tester"));
    setenv("DM_LAN_IP", "198.51.100.9/16", 1);
    dm_lan_load_room_config(&config);
    assert(!strcmp(config.local_ip, "198.51.100.9/16"));
    unsetenv("DM_LAN_IP");
    unsetenv("DM_ROOT");
    assert(unlink(path) == 0);
    assert(rmdir(root) == 0);

    uint32_t auto_ip = 0, auto_mask = 0, chosen_ip = 0, chosen_mask = 0;
    assert(dm_lan_interface(&auto_ip, &auto_mask) && auto_ip);
    char spec[64];
    assert(snprintf(spec, sizeof spec, "%u.%u.%u.%u/%u",
                    auto_ip >> 24, (auto_ip >> 16) & 255, (auto_ip >> 8) & 255, auto_ip & 255,
                    __builtin_popcount(auto_mask)) < (int)sizeof spec);
    setenv("DM_LAN_IP", spec, 1);
    assert(dm_lan_interface(&chosen_ip, &chosen_mask) && chosen_ip == auto_ip);
    assert(chosen_mask == auto_mask);
    setenv("DM_LAN_IP", "not-an-ip", 1);
    assert(!dm_lan_interface(&chosen_ip, &chosen_mask));
    unsetenv("DM_LAN_IP");
}

static void test_single_mac_direct(void) {
    unsetenv("DM_ROOT");
    setenv("DM_LAN_MODE", "lan", 1);
    setenv("DM_LAN_INSTANCE", "0", 1);
    dm_lan_config host_config = {.port = 23262, .trace = 1};
    dm_lan *host = dm_lan_create(&host_config, changed, NULL);
    assert(host);
    uint32_t ip = 0, mask = 0, bound_ip = 0;
    uint16_t bound_port = 0;
    assert(dm_lan_ipv4(host, &ip, &mask) == 0);
    assert(ip == 0x0a4d0002u && mask == 0xffffff00u);
    assert(dm_lan_test_udp_bound_address(host, &bound_ip, &bound_port) == 0);
    assert(bound_ip == 0x7f000001u && bound_port == host_config.port);

    setenv("DM_LAN_INSTANCE", "1", 1);
    dm_lan_config client_config = {.port = 23262, .trace = 1};
    dm_lan *client = dm_lan_create(&client_config, changed, NULL);
    assert(client);
    assert(dm_lan_ipv4(client, &ip, &mask) == 0);
    assert(ip == 0x0a4d0003u && mask == 0xffffff00u);
    assert(dm_lan_test_udp_bound_address(client, &bound_ip, &bound_port) == 0);
    assert(bound_ip == 0x7f000001u && bound_port == client_config.port + 1);

    assert(dm_lan_open_access_point(host) == 0);
    assert(dm_lan_open_station(client) == 0);
    test_network_config network = {
        .intent = {.local_communication_id = 0x0100000000000000ull, .scene_id = 1},
        .channel = 6,
        .node_count_max = 4,
        .ldn_version = 1,
    };
    test_security_config security = {.security_mode = 1};
    test_security_parameter parameter;
    memset(&parameter, 0, sizeof(parameter));
    memset(parameter.random, 0x5a, sizeof(parameter.random));
    test_user_config host_user, client_user;
    memset(&host_user, 0, sizeof(host_user));
    memset(&client_user, 0, sizeof(client_user));
    memcpy(host_user.user_name, "Host", 4);
    memcpy(client_user.user_name, "Client", 6);
    assert(dm_lan_create_network(host, &network, &security, &parameter, &host_user, 1) == 0);

    uint8_t found[DM_LAN_INFO_SIZE];
    int count = 0;
    assert(dm_lan_scan(client, found, &count, 1, NULL) == 0);
    assert(count == 1);
    assert(dm_lan_connect(client, found, &client_user, 1) == 0);
    wait_state(client, DM_LAN_STA_CONNECTED);
    uint8_t info[DM_LAN_INFO_SIZE];
    assert(dm_lan_network_info(client, info) == 0 && node_count(info) == 2);
    assert(dm_lan_network_info(host, info) == 0 && node_count(info) == 2);

    dm_lan_destroy(client);
    dm_lan_destroy(host);
    unsetenv("DM_LAN_INSTANCE");
    unsetenv("DM_LAN_MODE");
}

int main(void) {
    test_direct_mode_override();
    test_ip_override();
    test_single_mac_direct();
    setenv("DM_LAN_GAME_SSID", "Splatoon Raiders LAN", 1);
    uint8_t packet[32];
    const char body[] = "ldn";
    assert(dm_lan_packet_encode(packet, sizeof(packet), 7, body, sizeof(body)) == 12 + sizeof(body));
    uint8_t type = 0;
    const uint8_t *decoded = NULL;
    size_t decoded_size = 0;
    assert(dm_lan_packet_decode(packet, 12 + sizeof(body), &type, &decoded, &decoded_size) == 12 + sizeof(body));
    assert(type == 7 && decoded_size == sizeof(body) && !memcmp(decoded, body, sizeof(body)));

    uint8_t raw[DM_LAN_INFO_SIZE] = {0};
    memcpy(raw, "Splatoon Raiders LAN", 20);
    raw[0x67] = 2;
    uint8_t compressed[DM_LAN_INFO_SIZE];
    size_t compressed_size = compress_zero_run(raw, sizeof raw, compressed, sizeof compressed);
    assert(compressed_size && compressed_size < sizeof raw);
    uint8_t frame[sizeof compressed + 12] = {0};
    frame[0] = 0x00;
    frame[1] = 0x14;
    frame[2] = 0x45;
    frame[3] = 0x11;
    frame[4] = 3;
    frame[5] = 1;
    frame[6] = (uint8_t)compressed_size;
    frame[7] = (uint8_t)(compressed_size >> 8);
    frame[8] = (uint8_t)sizeof raw;
    frame[9] = (uint8_t)(sizeof raw >> 8);
    memcpy(frame + 12, compressed, compressed_size);
    uint8_t scratch[2048];
    assert(dm_lan_packet_decode(frame, 12 + compressed_size, &type, &decoded, &decoded_size) == 0);
    assert(dm_lan_packet_decode_into(frame, 12 + compressed_size, &type, &decoded, &decoded_size,
                                     scratch, sizeof scratch) == 12 + compressed_size);
    assert(type == 3 && decoded == scratch && decoded_size == sizeof raw);
    assert(!memcmp(decoded, raw, sizeof raw));
    frame[8] ^= 1;
    assert(dm_lan_packet_decode_into(frame, 12 + compressed_size, &type, &decoded, &decoded_size,
                                     scratch, sizeof scratch) == 0);

    setenv("DM_LAN_INSTANCE", "0", 1);
    uint64_t identity_a = dm_lan_identity_u64(0x4e53412dull);
    assert(identity_a == dm_lan_identity_u64(0x4e53412dull));
    setenv("DM_LAN_INSTANCE", "1", 1);
    uint64_t identity_b = dm_lan_identity_u64(0x4e53412dull);
    assert(identity_a != identity_b);
    unsetenv("DM_LAN_INSTANCE");

    dm_lan_config host_config = {
        .ip = 0x7f000001,
        .mask = 0xff000000,
        .port = 23152,
        .trace = 1,
    };
    dm_lan_config client_config = {
        .ip = 0x7f000001,
        .mask = 0xff000000,
        .port = 23153,
        .connect_port = 23152,
        .trace = 1,
    };
    dm_lan *host = dm_lan_create(&host_config, changed, NULL);
    dm_lan *client = dm_lan_create(&client_config, changed, NULL);
    assert(host && client);
    uint32_t bound_ip = 0;
    uint16_t bound_port = 0;
    assert(dm_lan_test_udp_bound_address(host, &bound_ip, &bound_port) == 0);
    assert(bound_ip == INADDR_ANY && bound_port == host_config.port);
    assert(dm_lan_open_access_point(host) == 0);
    assert(dm_lan_open_station(client) == 0);
    assert(dm_lan_set_accept_policy(host, 3) == 0);

    test_network_config network = {
        .intent = {.local_communication_id = 0x0100000000000000ull, .scene_id = 1},
        .channel = 6,
        .node_count_max = 8,
        .ldn_version = 1,
    };
    test_security_config security = {.security_mode = 1};
    test_security_parameter parameter;
    memset(&parameter, 0, sizeof(parameter));
    memset(parameter.random, 0x5a, sizeof(parameter.random));
    parameter.session.high = 0x1122334455667788ull;
    parameter.session.low = 0x99aabbccddeeff00ull;
    test_user_config host_user, client_user;
    memset(&host_user, 0, sizeof(host_user));
    memset(&client_user, 0, sizeof(client_user));
    memcpy(host_user.user_name, "Host", 4);
    memcpy(client_user.user_name, "Client", 6);

    assert(dm_lan_create_network(host, &network, &security, &parameter, &host_user, 1) == 0);
    uint8_t host_info[DM_LAN_INFO_SIZE];
    assert(dm_lan_network_info(host, host_info) == 0);
    assert(node_count(host_info) == 1);
    assert(host_info[0x62] == 3);
    int ssid_found = 0;
    for (int i = 0; i + 20 <= DM_LAN_INFO_SIZE; i++)
        if (!memcmp(host_info + i, "Splatoon Raiders LAN", 20)) ssid_found = 1;
    assert(ssid_found);

    assert(compressed_station_join((uint16_t)23152));
    for (int i = 0; i < 30; i++) {
        assert(dm_lan_network_info(host, host_info) == 0);
        if (node_count(host_info) == 1) break;
        usleep(50000);
    }
    assert(node_count(host_info) == 1);

    int changes_before = atomic_load(&changes);
    assert(dm_lan_connect(client, host_info, &client_user, 1) == 0);
    wait_state(client, DM_LAN_STA_CONNECTED);
    assert(atomic_load(&changes) > changes_before);

    uint8_t client_info[DM_LAN_INFO_SIZE];
    assert(dm_lan_network_info(client, client_info) == 0);
    assert(node_count(client_info) == 2);
    assert(dm_lan_network_info(host, host_info) == 0);
    assert(node_count(host_info) == 2);

    assert(dm_lan_disconnect(client) == 0);
    for (int i = 0; i < 30; i++) {
        assert(dm_lan_network_info(host, host_info) == 0);
        if (node_count(host_info) == 1) break;
        usleep(50000);
    }
    assert(node_count(host_info) == 1);

    assert(dm_lan_destroy_network(host) == 0);
    dm_lan_destroy(client);
    dm_lan_destroy(host);
    puts("ok dm_lan");
    return 0;
}
