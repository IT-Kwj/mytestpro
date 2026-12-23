#include "dm_nextendo_dns.h"

#include "dm_nextendo_route.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

_Static_assert(sizeof(dm_nextendo_addrinfo) == 48,
               "nn::socket::AddrInfo layout");

static void delay_first_npln_resolution(const char *host) {
    static _Atomic int done;
    if (!host || !strstr(host, "npln")) return;
    const char *enabled = getenv("DM_NEXTENDO");
    if (!enabled || strcmp(enabled, "1")) return;
    if (atomic_exchange(&done, 1)) return;
    long milliseconds = 0;
    const char *setting = getenv("DM_NEXTENDO_NPLN_DELAY_MS");
    if (setting && *setting) {
        char *end = NULL;
        long parsed = strtol(setting, &end, 10);
        if (end && !*end && parsed >= 0 && parsed <= 120000)
            milliseconds = parsed;
    }
    if (milliseconds > 0) usleep((useconds_t)milliseconds * 1000);
}

int dm_nextendo_resolve_addrinfo_layout(const char *host, const char *service,
                                        const dm_nextendo_addrinfo *hints,
                                        int cpp_layout,
                                        dm_nextendo_addrinfo **result) {
    if (result) *result = NULL;
    if (!host || !result) return EAI_NONAME;
    delay_first_npln_resolution(host);
    char routed[256];
    if (dm_nextendo_route_host(host, routed, sizeof routed)) return EAI_FAIL;
    struct addrinfo native_hints = {0}, *native = NULL;
    native_hints.ai_family = hints && hints->family ? hints->family : AF_INET;
    native_hints.ai_socktype = hints ? hints->socktype : SOCK_STREAM;
    native_hints.ai_protocol = hints ? hints->protocol : 0;
    native_hints.ai_flags = hints ? hints->flags : 0;
    struct in_addr numeric;
    if (inet_pton(AF_INET, routed, &numeric) == 1)
        native_hints.ai_flags |= AI_NUMERICHOST;
    int status = getaddrinfo(routed, service, &native_hints, &native);
    if (status) return status;
    dm_nextendo_addrinfo *head = NULL, *tail = NULL;
    for (struct addrinfo *it = native; it; it = it->ai_next) {
        if (!it->ai_addr || it->ai_addrlen < sizeof(struct sockaddr_in) ||
            it->ai_family != AF_INET)
            continue;
        // A typed result is still mutable state owned by the caller until it
        // frees it. A process-global ring allowed a concurrent resolver call to
        // replace the node while NPLN still held it, corrupting adjacent state.
        dm_nextendo_addrinfo *node = calloc(1, sizeof *node);
        void *address = malloc(it->ai_addrlen);
        if (!node || !address) {
            free(node);
            free(address);
            dm_nextendo_free_addrinfo(head);
            freeaddrinfo(native);
            return EAI_MEMORY;
        }
        memcpy(address, it->ai_addr, it->ai_addrlen);
        node->flags = it->ai_flags;
        node->family = it->ai_family;
        node->socktype = it->ai_socktype;
        node->protocol = it->ai_protocol;
        node->address_length = (uint32_t)it->ai_addrlen;
        node->address = address;
        if (cpp_layout) node->canonical_name = address;
        if (!cpp_layout && (native_hints.ai_flags & AI_CANONNAME) &&
            it->ai_canonname)
            node->canonical_name = strdup(it->ai_canonname);
        const char *trace = getenv("DM_NEXTENDO_TRACE");
        if (trace && !strcmp(trace, "1")) {
            const uint8_t *raw = address;
            fprintf(stderr,
                    "[nextendo] AddrInfo layout=%s routed=%s service=%s "
                    "hints=%d/%d/%d/%d family=%d type=%d protocol=%d "
                    "addrlen=%u bytes=%02x%02x%02x%02x%02x%02x%02x%02x"
                    "%02x%02x%02x%02x%02x%02x%02x%02x\n",
                    cpp_layout ? "typed" : "plain", routed,
                    service ? service : "-",
                    hints ? hints->flags : 0,
                    hints ? hints->family : 0,
                    hints ? hints->socktype : 0,
                    hints ? hints->protocol : 0,
                    node->family, node->socktype, node->protocol,
                    node->address_length,
                    raw[0], raw[1], raw[2], raw[3],
                    raw[4], raw[5], raw[6], raw[7],
                    raw[8], raw[9], raw[10], raw[11],
                    raw[12], raw[13], raw[14], raw[15]);
        }
        if (tail) tail->next = node;
        else head = node;
        tail = node;
        break;
    }
    freeaddrinfo(native);
    if (!head) return EAI_FAMILY;
    *result = head;
    return 0;
}

int dm_nextendo_resolve_addrinfo(const char *host, const char *service,
                                 const dm_nextendo_addrinfo *hints,
                                 dm_nextendo_addrinfo **result) {
    return dm_nextendo_resolve_addrinfo_layout(host, service, hints, 0, result);
}

void dm_nextendo_free_addrinfo(dm_nextendo_addrinfo *result) {
    while (result) {
        dm_nextendo_addrinfo *next = result->next;
        free(result->address);
        if (result->canonical_name != result->address)
            free(result->canonical_name);
        free(result);
        result = next;
    }
}

const char *dm_nextendo_gai_strerror(int error) {
    switch (error) {
    case 0: return "success";
    case EAI_AGAIN: return "temporary DNS failure";
    case EAI_NONAME: return "host not found";
    case EAI_MEMORY: return "out of memory";
    case EAI_FAMILY: return "no IPv4 address";
    default: return "DNS lookup failed";
    }
}
