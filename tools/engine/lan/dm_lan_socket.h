#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct dm_lan_sockets dm_lan_sockets;
typedef struct dm_lan dm_lan;

dm_lan_sockets *dm_lan_sockets_create(void);
void dm_lan_sockets_destroy(dm_lan_sockets *sockets);
int dm_lan_sockets_use_lan(dm_lan_sockets *sockets, dm_lan *lan);
void dm_lan_sockets_forget_lan(dm_lan_sockets *sockets, dm_lan *lan);

int dm_lan_sock_error(dm_lan_sockets *sockets);
void dm_lan_sock_set_error(dm_lan_sockets *sockets, int error);
int dm_lan_sock_socket(dm_lan_sockets *sockets, int family, int type, int protocol);
int dm_lan_sock_type(dm_lan_sockets *sockets, int fd);
int dm_lan_sock_close(dm_lan_sockets *sockets, int fd);
int dm_lan_sock_duplicate(dm_lan_sockets *sockets, int fd, unsigned flags);
int dm_lan_sock_bind(dm_lan_sockets *sockets, int fd, const void *address, unsigned size);
int dm_lan_sock_connect(dm_lan_sockets *sockets, int fd, const void *address, unsigned size);
int dm_lan_sock_listen(dm_lan_sockets *sockets, int fd, int backlog);
int dm_lan_sock_accept(dm_lan_sockets *sockets, int fd, void *address, unsigned *size);
int dm_lan_sock_name(dm_lan_sockets *sockets, int fd, void *address, unsigned *size, int peer);
int dm_lan_sock_fcntl(dm_lan_sockets *sockets, int fd, int command, int value);
int dm_lan_sock_setopt(dm_lan_sockets *sockets, int fd, int level, int option, const void *value, unsigned size);
int dm_lan_sock_getopt(dm_lan_sockets *sockets, int fd, int level, int option, void *value, unsigned *size);
long dm_lan_sock_sendto(dm_lan_sockets *sockets, int fd, const void *data, unsigned long size,
                        int flags, const void *address, unsigned address_size);
long dm_lan_sock_recvfrom(dm_lan_sockets *sockets, int fd, void *data, unsigned long size,
                          int flags, void *address, unsigned *address_size);
long dm_lan_sock_sendmsg(dm_lan_sockets *sockets, int fd, const void *message, int flags);
long dm_lan_sock_recvmsg(dm_lan_sockets *sockets, int fd, void *message, int flags);
long dm_lan_sock_read(dm_lan_sockets *sockets, int fd, void *data, unsigned long size);
long dm_lan_sock_write(dm_lan_sockets *sockets, int fd, const void *data, unsigned long size);
int dm_lan_sock_shutdown(dm_lan_sockets *sockets, int fd, int how);
int dm_lan_sock_poll(dm_lan_sockets *sockets, void *fds, uint64_t count, int timeout_ms);
int dm_lan_sock_select(dm_lan_sockets *sockets, int nfds, uint64_t *read_set, uint64_t *write_set,
                       uint64_t *error_set, const int64_t *timeout);

/* Tests use this to check the raw ICMP receive normalization. */
size_t dm_lan_sock_normalize_icmp(void *packet, size_t size, uint32_t *source);
