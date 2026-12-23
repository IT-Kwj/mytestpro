#include "hle.h"
#include "dm_nextendo.h"
#include "dm_nextendo_dns.h"

static int nextendo_getaddrinfo(const char *host, const char *service,
                                const void *hints, void **result,
                                int cpp_layout) {
    if (!dm_nextendo_enabled()) {
        if (result) *result = NULL;
        return 4;
    }
    dm_nextendo_addrinfo *found = NULL;
    int error = dm_nextendo_resolve_addrinfo_layout(
        host, service, hints, cpp_layout, &found);
    if (!error && result) *result = found;
    if (dm_nextendo_trace())
        LOG("[nextendo] GetAddrInfo(%s, %s) -> %d",
            host ? host : "-", service ? service : "-", error);
    return error;
}

#define NX_GETADDRINFO(mangled, name, layout) \
    HLE_FORCE(mangled, "Nextendo real resolver; other modes keep the cut", \
              int, name, const char *host, const char *service, \
              const void *hints, void **result, const void *options, \
              unsigned long option_count) { \
        (void)options; (void)option_count; \
        return nextendo_getaddrinfo(host, service, hints, result, layout); \
    }

NX_GETADDRINFO(
    "_ZN2nn6socket6detail11GetAddrInfoEPKcS3_PKNS0_8AddrInfoEPPS4_PKNS0_14ResolverOptionEm",
    h_nx_sk_GetAddrInfoDetailTyped, 1)
NX_GETADDRINFO(
    "_ZN2nn6socket6detail11GetAddrInfoEPKcS3_PK8addrinfoPPS4_PKNS0_14ResolverOptionEm",
    h_nx_sk_GetAddrInfoDetailPlain, 0)
NX_GETADDRINFO(
    "_ZN2nn6socket11GetAddrInfoEPKcS2_PKNS0_8AddrInfoEPPS3_PKNS0_14ResolverOptionEm",
    h_nx_sk_GetAddrInfoTyped, 1)
NX_GETADDRINFO(
    "_ZN2nn6socket11GetAddrInfoEPKcS2_PK8addrinfoPPS3_PKNS0_14ResolverOptionEm",
    h_nx_sk_GetAddrInfoPlain, 0)
