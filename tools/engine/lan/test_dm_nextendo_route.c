#include "dm_nextendo_route.h"

#include <arpa/inet.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *dm_nextendo_server_host(void) { return getenv("DM_NEXTENDO_SERVER_HOST"); }
const char *dm_nextendo_nat_host(void) { return getenv("DM_NEXTENDO_NAT_HOST"); }

int main(void) {
    char out[256];
    setenv("DM_NEXTENDO_SERVER_HOST", "nex.nextendo.test", 1);
    setenv("DM_NEXTENDO_NAT_HOST", "nat.nextendo.test", 1);

    assert(dm_nextendo_route_host("t-abc.lp1.n.n.srv.nintendo.net",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("nncs2-abc.lp1.n.n.srv.nintendo.net",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nat.nextendo.test"));
    assert(dm_nextendo_route_host("example.test", out, sizeof out) == 0);
    assert(!strcmp(out, "example.test"));
    assert(dm_nextendo_route_host("t-%.nintendo.net", out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("T-ABC.NINTENDO.NET.", out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("accounts.nintendo.com",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("nintendo.net", out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("t-abc.nintendowifi.net",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("service.demonware.net",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nex.nextendo.test"));
    assert(dm_nextendo_route_host("g2b309e01-lp1.s.n.srv.nintendo.net",
                                  out, sizeof out) == 0);
    assert(!strcmp(out, "nat.nextendo.test"));

    uint32_t address = 0;
    assert(dm_nextendo_route_ipv4("127.0.0.1", &address) == 0);
    char text[INET_ADDRSTRLEN];
    assert(inet_ntop(AF_INET, &address, text, sizeof text));
    assert(!strcmp(text, "127.0.0.1"));

    puts("ok dm_nextendo_route");
    return 0;
}
