#include "dm_lan_socket.h"
#include "dm_lan.h"

#include <arpa/inet.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>

static void address(uint8_t out[16], uint32_t ip, uint16_t port) {
    uint8_t value[16] = {16, 2, (uint8_t)(port >> 8), (uint8_t)port,
                         (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip};
    memcpy(out, value, sizeof(value));
}

static uint16_t port_of(const uint8_t address[16]) {
    return (uint16_t)((unsigned)address[2] << 8 | address[3]);
}

typedef struct {
    int32_t fd;
    int16_t events;
    int16_t revents;
} test_pollfd;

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
} test_msghdr;

static void *clear_error_from_other_thread(void *opaque) {
    dm_lan_sock_set_error(opaque, 0);
    return NULL;
}

int main(void) {
    dm_lan_sockets *sockets = dm_lan_sockets_create();
    assert(sockets);

    dm_lan_sock_set_error(sockets, 11);
    pthread_t thread;
    assert(pthread_create(&thread, NULL, clear_error_from_other_thread, sockets) == 0);
    assert(pthread_join(thread, NULL) == 0);
    assert(dm_lan_sock_error(sockets) == 11);
    dm_lan_sock_set_error(sockets, 0);

    int udp_a = dm_lan_sock_socket(sockets, 2, 2, 0);
    int udp_b = dm_lan_sock_socket(sockets, 2, 2, 0);
    int icmp = dm_lan_sock_socket(sockets, 2, 3, IPPROTO_ICMP);
    assert(udp_a >= 128 && udp_b >= 128);
    assert(icmp >= 128);
    uint8_t bind_address[16];
    address(bind_address, 0x7f000001, 0);
    assert(dm_lan_sock_bind(sockets, udp_a, bind_address, sizeof(bind_address)) == 0);
    unsigned address_size = sizeof(bind_address);
    assert(dm_lan_sock_name(sockets, udp_a, bind_address, &address_size, 0) == 0);
    assert(address_size == 16 && port_of(bind_address) != 0);
    address(bind_address, 0x7f000001, 0);
    assert(dm_lan_sock_bind(sockets, udp_b, bind_address, sizeof(bind_address)) == 0);
    address_size = sizeof(bind_address);
    assert(dm_lan_sock_name(sockets, udp_b, bind_address, &address_size, 0) == 0);
    assert(dm_lan_sock_fcntl(sockets, udp_b, 4, 0x800) == 0);
    char empty[8];
    assert(dm_lan_sock_recvfrom(sockets, udp_b, empty, sizeof(empty), 0x80, NULL, NULL) == -1);
    assert(dm_lan_sock_error(sockets) == 11);

    assert(dm_lan_sock_sendto(sockets, udp_a, "udp", 3, 0, bind_address, sizeof(bind_address)) == 3);
    test_pollfd pollfd = {.fd = udp_b, .events = 1};
    assert(dm_lan_sock_poll(sockets, &pollfd, 1, 1000) == 1 && pollfd.revents == 1);
    char data[8];
    uint8_t from[16];
    unsigned from_size = sizeof(from);
    assert(dm_lan_sock_recvfrom(sockets, udp_b, data, sizeof(data), 0, from, &from_size) == 3);
    assert(!memcmp(data, "udp", 3));

    uint8_t icmp_packet[28] = {
        0x45, 0x00, 0x08, 0x00, 0x0d, 0xc2, 0x00, 0x00,
        0xff, 0x01, 0x33, 0xfa, 172, 16, 145, 1,
        172, 16, 145, 2, 0x00, 0x00, 0xff, 0xff,
        0x00, 0x00, 0x00, 0x00,
    };
    uint32_t source = 0;
    assert(dm_lan_sock_normalize_icmp(icmp_packet, sizeof(icmp_packet), &source) == sizeof(icmp_packet));
    assert(source == htonl(0xac109101));
    assert(icmp_packet[2] == 0 && icmp_packet[3] == sizeof(icmp_packet));
    assert(!memcmp(icmp_packet + 20, "\x00\x00\xff\xff\x00\x00\x00\x00", 8));

    int listener = dm_lan_sock_socket(sockets, 2, 1, 0);
    int client = dm_lan_sock_socket(sockets, 2, 1, 0);
    assert(listener >= 128 && client >= 128);
    uint32_t option = 1;
    uint64_t option64 = 1;
    assert(dm_lan_sock_setopt(sockets, client, 0xffff, 0x10000,
                              &option, sizeof option) == 0);
    assert(dm_lan_sock_setopt(sockets, client, 6, 1,
                              &option, sizeof option) == 0);
    unsigned option_size = sizeof option;
    assert(dm_lan_sock_getopt(sockets, client, 6, 1,
                              &option, &option_size) == 0);
    assert(dm_lan_sock_setopt(sockets, client, 0xffff, 0x80000001,
                              &option64, sizeof option64) == 0);
    address(bind_address, 0x7f000001, 0);
    assert(dm_lan_sock_bind(sockets, listener, bind_address, sizeof(bind_address)) == 0);
    assert(dm_lan_sock_listen(sockets, listener, 4) == 0);
    address_size = sizeof(bind_address);
    assert(dm_lan_sock_name(sockets, listener, bind_address, &address_size, 0) == 0);
    assert(dm_lan_sock_connect(sockets, client, bind_address, sizeof(bind_address)) == 0);
    pollfd = (test_pollfd){.fd = listener, .events = 1};
    assert(dm_lan_sock_poll(sockets, &pollfd, 1, 1000) == 1);
    address_size = sizeof(from);
    int accepted = dm_lan_sock_accept(sockets, listener, from, &address_size);
    assert(accepted >= 128);
    assert(dm_lan_sock_write(sockets, client, "tcp", 3) == 3);
    assert(dm_lan_sock_read(sockets, accepted, data, sizeof(data)) == 3 && !memcmp(data, "tcp", 3));
    struct iovec iov = {.iov_base = "msg", .iov_len = 3};
    test_msghdr message = {.iov = &iov, .iov_length = 1};
    assert(dm_lan_sock_sendmsg(sockets, client, &message, 0) == 3);
    memset(data, 0, sizeof(data));
    iov.iov_base = data;
    iov.iov_len = sizeof(data);
    assert(dm_lan_sock_recvmsg(sockets, accepted, &message, 0) == 3 && !memcmp(data, "msg", 3));

    assert(dm_lan_sock_close(sockets, accepted) == 0);
    assert(dm_lan_sock_close(sockets, client) == 0);
    assert(dm_lan_sock_close(sockets, listener) == 0);
    assert(dm_lan_sock_close(sockets, udp_a) == 0);
    assert(dm_lan_sock_close(sockets, udp_b) == 0);
    assert(dm_lan_sock_close(sockets, icmp) == 0);
    dm_lan_sockets_destroy(sockets);

    uint32_t host_ip = 0, host_mask = 0;
    if (dm_lan_interface(&host_ip, &host_mask)) {
        setenv("DM_LAN_INSTANCE", "0", 1);
        dm_lan_sockets *instance_a = dm_lan_sockets_create();
        dm_lan_sockets *instance_b = dm_lan_sockets_create();
        assert(instance_a && instance_b);
        int udp_a = dm_lan_sock_socket(instance_a, 2, 2, 0);
        int udp_b = dm_lan_sock_socket(instance_b, 2, 2, 0);
        address(bind_address, 0, 11452);
        assert(dm_lan_sock_bind(instance_a, udp_a, bind_address, sizeof(bind_address)) == 0);
        setenv("DM_LAN_INSTANCE", "1", 1);
        assert(dm_lan_sock_bind(instance_b, udp_b, bind_address, sizeof(bind_address)) == 0);
        assert(dm_lan_sock_fcntl(instance_a, udp_a, 4, 0x800) == 0);
        assert(dm_lan_sock_fcntl(instance_b, udp_b, 4, 0x800) == 0);

        address(bind_address, 0x0a4d00ff, 11452);
        setenv("DM_LAN_INSTANCE", "0", 1);
        assert(dm_lan_sock_sendto(instance_a, udp_a, "dual", 4, 0, bind_address, sizeof(bind_address)) == 4);
        setenv("DM_LAN_INSTANCE", "1", 1);
        pollfd = (test_pollfd){.fd = udp_b, .events = 1};
        assert(dm_lan_sock_poll(instance_b, &pollfd, 1, 1000) == 1);
        setenv("DM_LAN_INSTANCE", "0", 1);
        setenv("DM_LAN_INSTANCE", "1", 1);
        from_size = sizeof(from);
        assert(dm_lan_sock_recvfrom(instance_b, udp_b, data, sizeof(data), 0, from, &from_size) == 4);
        uint32_t source_ip = 0;
        memcpy(&source_ip, from + 4, sizeof(source_ip));
        assert(ntohl(source_ip) == 0x0a4d0002 && port_of(from) == 11452);

        address(bind_address, 0x0a4d0002, 11452);
        setenv("DM_LAN_INSTANCE", "1", 1);
        assert(dm_lan_sock_sendto(instance_b, udp_b, "peer", 4, 0, bind_address, sizeof(bind_address)) == 4);
        setenv("DM_LAN_INSTANCE", "0", 1);
        pollfd = (test_pollfd){.fd = udp_a, .events = 1};
        assert(dm_lan_sock_poll(instance_a, &pollfd, 1, 1000) == 1);
        from_size = sizeof(from);
        assert(dm_lan_sock_recvfrom(instance_a, udp_a, data, sizeof(data), 0, from, &from_size) == 4);
        memcpy(&source_ip, from + 4, sizeof(source_ip));
        assert(ntohl(source_ip) == 0x0a4d0003 && port_of(from) == 11452);

        int pia_a = dm_lan_sock_socket(instance_a, AF_INET, SOCK_DGRAM, 0);
        int pia_b = dm_lan_sock_socket(instance_b, AF_INET, SOCK_DGRAM, 0);
        assert(pia_a >= 128 && pia_b >= 128);
        setenv("DM_LAN_INSTANCE", "0", 1);
        address(bind_address, 0, 12345);
        assert(dm_lan_sock_bind(instance_a, pia_a, bind_address, sizeof(bind_address)) == 0);
        setenv("DM_LAN_INSTANCE", "1", 1);
        assert(dm_lan_sock_bind(instance_b, pia_b, bind_address, sizeof(bind_address)) == 0);
        assert(dm_lan_sock_fcntl(instance_a, pia_a, 4, 0x800) == 0);
        assert(dm_lan_sock_fcntl(instance_b, pia_b, 4, 0x800) == 0);

        address(bind_address, 0x0a4d0003, 12345);
        setenv("DM_LAN_INSTANCE", "0", 1);
        assert(dm_lan_sock_sendto(instance_a, pia_a, "pia1", 4, 0, bind_address, sizeof(bind_address)) == 4);
        setenv("DM_LAN_INSTANCE", "1", 1);
        pollfd = (test_pollfd){.fd = pia_b, .events = 1};
        assert(dm_lan_sock_poll(instance_b, &pollfd, 1, 1000) == 1);
        from_size = sizeof(from);
        assert(dm_lan_sock_recvfrom(instance_b, pia_b, data, sizeof(data), 0, from, &from_size) == 4);
        memcpy(&source_ip, from + 4, sizeof(source_ip));
        assert(ntohl(source_ip) == 0x0a4d0002 && port_of(from) == 12345);

        address(bind_address, 0x0a4d0002, 12345);
        setenv("DM_LAN_INSTANCE", "1", 1);
        assert(dm_lan_sock_sendto(instance_b, pia_b, "pia2", 4, 0, bind_address, sizeof(bind_address)) == 4);
        setenv("DM_LAN_INSTANCE", "0", 1);
        pollfd = (test_pollfd){.fd = pia_a, .events = 1};
        assert(dm_lan_sock_poll(instance_a, &pollfd, 1, 1000) == 1);
        from_size = sizeof(from);
        assert(dm_lan_sock_recvfrom(instance_a, pia_a, data, sizeof(data), 0, from, &from_size) == 4);
        memcpy(&source_ip, from + 4, sizeof(source_ip));
        assert(ntohl(source_ip) == 0x0a4d0003 && port_of(from) == 12345);

        assert(dm_lan_sock_close(instance_a, pia_a) == 0);
        assert(dm_lan_sock_close(instance_b, pia_b) == 0);
        assert(dm_lan_sock_close(instance_a, udp_a) == 0);
        assert(dm_lan_sock_close(instance_b, udp_b) == 0);
        dm_lan_sockets_destroy(instance_a);
        dm_lan_sockets_destroy(instance_b);
        unsetenv("DM_LAN_INSTANCE");
    }

    setenv("DM_LAN_MODE", "nextendo", 1);
    setenv("DM_NEXTENDO_CLOSE_QUARANTINE_MS", "80", 1);
    dm_lan_sockets *nextendo = dm_lan_sockets_create();
    assert(nextendo);
    int retired_stream = dm_lan_sock_socket(nextendo, AF_INET, SOCK_STREAM, 0);
    assert(retired_stream >= 128);
    assert(dm_lan_sock_close(nextendo, retired_stream) == 0);
    assert(dm_lan_sock_type(nextendo, retired_stream) == -1);
    int fresh_stream = dm_lan_sock_socket(nextendo, AF_INET, SOCK_STREAM, 0);
    assert(fresh_stream >= 128 && fresh_stream != retired_stream);
    usleep(120000);
    int reused_stream = dm_lan_sock_socket(nextendo, AF_INET, SOCK_STREAM, 0);
    assert(reused_stream == retired_stream);
    int shared_stream = dm_lan_sock_duplicate(nextendo, fresh_stream, 0);
    assert(shared_stream >= 128 && shared_stream != fresh_stream);
    assert(dm_lan_sock_type(nextendo, shared_stream) == SOCK_STREAM);
    assert(dm_lan_sock_close(nextendo, fresh_stream) == 0);
    assert(dm_lan_sock_type(nextendo, shared_stream) == -1);
    assert(dm_lan_sock_close(nextendo, reused_stream) == 0);
    int parked_udp = dm_lan_sock_socket(nextendo, AF_INET, SOCK_DGRAM, 0);
    assert(parked_udp >= 128);
    address(bind_address, 0x7f000001, 0);
    assert(dm_lan_sock_bind(nextendo, parked_udp, bind_address, sizeof(bind_address)) == 0);
    address_size = sizeof(bind_address);
    assert(dm_lan_sock_name(nextendo, parked_udp, bind_address, &address_size, 0) == 0);
    uint16_t parked_port = port_of(bind_address);
    assert(parked_port != 0);
    uint32_t ttl = 64;
    assert(dm_lan_sock_setopt(nextendo, parked_udp, IPPROTO_IP, 4, &ttl, sizeof(ttl)) == 0);
    assert(dm_lan_sock_close(nextendo, parked_udp) == 0);

    int reused_udp = dm_lan_sock_socket(nextendo, AF_INET, SOCK_DGRAM, 0);
    assert(reused_udp >= 128);
    address(bind_address, 0x7f000001, parked_port);
    assert(dm_lan_sock_bind(nextendo, reused_udp, bind_address, sizeof(bind_address)) == 0);
    address_size = sizeof(bind_address);
    assert(dm_lan_sock_name(nextendo, reused_udp, bind_address, &address_size, 0) == 0);
    assert(port_of(bind_address) == parked_port);
    assert(dm_lan_sock_close(nextendo, reused_udp) == 0);
    dm_lan_sockets_destroy(nextendo);
    unsetenv("DM_NEXTENDO_CLOSE_QUARANTINE_MS");
    unsetenv("DM_LAN_MODE");

    puts("ok dm_lan_socket");
    return 0;
}
