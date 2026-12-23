#include "dm_nextendo.h"
#include "dm_lan_auth.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_host;
static int g_capability;

int dm_lan_auth_host_enabled(void) {
    return g_host;
}

int dm_lan_auth_capability_allowed(int capability) {
    return capability != 0 && (g_capability & capability) == capability;
}

int main(void) {
    setenv("DM_LAN_MODE", "nextendo", 1);
    setenv("DM_NEXTENDO", "1", 1);
    setenv("DM_NEXTENDO_SERVER_HOST", "nex.example", 1);
    setenv("DM_NEXTENDO_NAT_HOST", "nat.example", 1);
    setenv("DM_NEXTENDO_NEX_TOKEN", "nx2-test", 1);
    setenv("DM_NEXTENDO_CA_FILE", "/tmp/nextendo-ca.pem", 1);
    setenv("DM_NEXTENDO_USERNAME", "HermitTest", 1);
    setenv("DM_NEXTENDO_PID", "12345", 1);
    setenv("DM_NEXTENDO_ACCOUNT_ID", "0123456789abcdef", 1);

    g_host = 1;
    g_capability = DM_LAN_AUTH_CAP_NEXTENDO;
    assert(dm_nextendo_enabled());
    assert(dm_nextendo_server_host()[0]);
    assert(dm_nextendo_nat_host()[0]);
    assert(dm_nextendo_nex_token()[0]);
    assert(dm_nextendo_ca_file()[0]);
    char name[33];
    assert(dm_nextendo_username(name, sizeof name) == 0);
    assert(!strcmp(name, "HermitTest"));
    assert(dm_nextendo_account_id() == 0x0123456789abcdefull);
    unsetenv("DM_NEXTENDO_ACCOUNT_ID");
    assert(dm_nextendo_account_id() == 12345);
    setenv("DM_NEXTENDO_ACCOUNT_ID", "0123456789abcdef", 1);
    char token[4096];
    size_t token_size = dm_nextendo_id_token(token, sizeof token);
    assert(token_size > 512);
    static const char header[] =
        "eyJhbGciOiJSUzI1NiIsImtpZCI6Im5leHRlbmRvLWJhYXMta2V5LTEiLCJ0eXAiOiJpZF90b2tlbiIsImprdSI6Imh0dHBzOi8vZTBkNjdjNTA5ZmIyMDM4NThlYmNiMmZlM2Y4OGMyYWEuYmFhcy5uaW50ZW5kby5jb20vMS4wLjAvY2VydGlmaWNhdGVzIn0.";
    assert(!strncmp(token, header, sizeof header - 1));
    int dots = 0;
    for (const char *p = token; *p; p++) dots += *p == '.';
    assert(dots == 2);
    dm_nextendo_connect_result(0);
    assert(dm_nextendo_reconnect_count() == 0);
    dm_nextendo_connect_result(1);
    dm_nextendo_connect_result(0);
    assert(dm_nextendo_reconnect_count() == 1);

    g_capability = DM_LAN_AUTH_CAP_DIRECT;
    assert(!dm_nextendo_enabled());
    g_capability = DM_LAN_AUTH_CAP_NEXTENDO;
    g_host = 0;
    assert(!dm_nextendo_enabled());
    g_host = 1;
    setenv("DM_NEXTENDO", "0", 1);
    assert(!dm_nextendo_enabled());
    setenv("DM_NEXTENDO", "1", 1);
    setenv("DM_LAN_MODE", "direct", 1);
    assert(!dm_nextendo_enabled());

    puts("ok dm_nextendo");
    return 0;
}
