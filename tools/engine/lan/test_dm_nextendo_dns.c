#include "dm_nextendo_dns.h"
#include "dm_nextendo_route.h"

#include <arpa/inet.h>
#include <assert.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *dm_nextendo_server_host(void) { return getenv("DM_NEXTENDO_SERVER_HOST"); }
const char *dm_nextendo_nat_host(void) { return getenv("DM_NEXTENDO_NAT_HOST"); }

int main(void) {
    setenv("DM_NEXTENDO_SERVER_HOST", "localhost", 1);
    setenv("DM_NEXTENDO_NAT_HOST", "localhost", 1);
    dm_nextendo_addrinfo hints = {
        .family = AF_INET,
        .socktype = SOCK_STREAM,
    };
    dm_nextendo_addrinfo *result = NULL;
    int status = dm_nextendo_resolve_addrinfo(
        "t-abc.%.n.n.srv.nintendo.net", "443", &hints, &result);
    assert(status == 0);
    assert(result && result->family == AF_INET);
    assert(result->address_length >= sizeof(struct sockaddr_in));
    struct sockaddr_in *address = result->address;
    char text[INET_ADDRSTRLEN];
    assert(inet_ntop(AF_INET, &address->sin_addr, text, sizeof text));
    assert(!strcmp(text, "127.0.0.1"));
    assert(ntohs(address->sin_port) == 443);
    dm_nextendo_free_addrinfo(result);

    dm_nextendo_addrinfo *typed = NULL;
    assert(dm_nextendo_resolve_addrinfo_layout(
        "t-abc.%.n.n.srv.nintendo.net", "443", &hints, 1, &typed) == 0);
    assert(typed && typed->canonical_name);
    assert(typed->address == (void *)typed->canonical_name);
    assert(typed->address_length >= sizeof(struct sockaddr_in));
    dm_nextendo_addrinfo *typed_again = NULL;
    assert(dm_nextendo_resolve_addrinfo_layout(
        "t-abc.%.n.n.srv.nintendo.net", "443", &hints, 1,
        &typed_again) == 0);
    assert(typed_again && typed_again != typed);
    dm_nextendo_free_addrinfo(typed);
    dm_nextendo_free_addrinfo(typed_again);

    enum { TYPED_RESULTS = 80 };
    dm_nextendo_addrinfo *many[TYPED_RESULTS] = {0};
    for (int i = 0; i < TYPED_RESULTS; i++) {
        assert(dm_nextendo_resolve_addrinfo_layout(
            "t-abc.%.n.n.srv.nintendo.net", "443", &hints, 1,
            &many[i]) == 0);
        assert(many[i] && many[i]->address == many[i]->canonical_name);
    }
    struct sockaddr_in *first_address = many[0]->address;
    assert(inet_ntop(AF_INET, &first_address->sin_addr, text, sizeof text));
    for (int i = 0; i < TYPED_RESULTS; i++)
        dm_nextendo_free_addrinfo(many[i]);

    result = NULL;
    assert(dm_nextendo_resolve_addrinfo(
        "does-not-exist.invalid", "443", &hints, &result) != 0);
    assert(result == NULL);
    puts("ok dm_nextendo_dns");
    return 0;
}
