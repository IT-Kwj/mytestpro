#pragma once

#include <stdint.h>

typedef struct dm_nextendo_addrinfo {
    int flags;
    int family;
    int socktype;
    int protocol;
    uint32_t address_length;
    char *canonical_name;
    void *address;
    struct dm_nextendo_addrinfo *next;
} dm_nextendo_addrinfo;

int dm_nextendo_resolve_addrinfo(const char *host, const char *service,
                                 const dm_nextendo_addrinfo *hints,
                                 dm_nextendo_addrinfo **result);
int dm_nextendo_resolve_addrinfo_layout(const char *host, const char *service,
                                        const dm_nextendo_addrinfo *hints,
                                        int cpp_layout,
                                        dm_nextendo_addrinfo **result);
void dm_nextendo_free_addrinfo(dm_nextendo_addrinfo *result);
const char *dm_nextendo_gai_strerror(int error);
