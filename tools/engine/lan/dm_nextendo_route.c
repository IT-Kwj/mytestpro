#include "dm_nextendo_route.h"

#include "dm_nextendo.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static int domain_or_subdomain(const char *name, const char *domain) {
    if (!strcasecmp(name, domain)) return 1;
    size_t name_length = strlen(name), domain_length = strlen(domain);
    return name_length > domain_length &&
           name[name_length - domain_length - 1] == '.' &&
           !strcasecmp(name + name_length - domain_length, domain);
}

int dm_nextendo_route_host(const char *input, char *out, size_t capacity) {
    if (!input || !out || !capacity) return -1;
    char expanded[256];
    size_t used = 0;
    for (size_t i = 0; input[i] && used + 1 < sizeof expanded; i++) {
        if (input[i] != '%') {
            expanded[used++] = input[i];
            continue;
        }
        for (const char *env = "lp1"; *env && used + 1 < sizeof expanded; env++)
            expanded[used++] = *env;
    }
    if (input[used] && used + 1 >= sizeof expanded) return -1;
    expanded[used] = 0;
    if (used && expanded[used - 1] == '.') expanded[--used] = 0;

    // Nextendo rewrites Nintendo Account discovery to the BAAS host before
    // the normal Nintendo-domain route is applied.
    if (!strcasecmp(expanded, "accounts.nintendo.com") ||
        !strcasecmp(expanded, "api.accounts.nintendo.com")) {
        const char *baas =
            "e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com";
        snprintf(expanded, sizeof expanded, "%s", baas);
    }

    const char *route = NULL;
    if (!strncasecmp(expanded, "nncs2-", 6) ||
        !strcasecmp(expanded, "g2b309e01-lp1.s.n.srv.nintendo.net") ||
        !strcasecmp(expanded, "g2df33d01-lp1.p.srv.nintendo.net"))
        route = dm_nextendo_nat_host();
    else if (domain_or_subdomain(expanded, "nintendo.net") ||
             domain_or_subdomain(expanded, "nintendo.com") ||
             domain_or_subdomain(expanded, "nintendowifi.net") ||
             domain_or_subdomain(expanded, "nintendo.co.jp") ||
             domain_or_subdomain(expanded, "demonware.net"))
        route = dm_nextendo_server_host();
    if (!route || !*route) route = expanded;
    int written = snprintf(out, capacity, "%s", route);
    return written >= 0 && (size_t)written < capacity ? 0 : -1;
}

int dm_nextendo_route_ipv4(const char *input, uint32_t *network_order_address) {
    char host[256];
    if (dm_nextendo_route_host(input, host, sizeof host)) return -1;
    struct addrinfo hints = {
        .ai_family = AF_INET,
        .ai_socktype = SOCK_STREAM,
    };
    struct addrinfo *result = NULL;
    if (getaddrinfo(host, NULL, &hints, &result) || !result) return -1;
    uint32_t address = ((struct sockaddr_in *)result->ai_addr)->sin_addr.s_addr;
    freeaddrinfo(result);
    if (network_order_address) *network_order_address = address;
    return 0;
}
