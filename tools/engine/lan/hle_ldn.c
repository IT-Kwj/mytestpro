/* LAN local-play transport for Mario Kart World's Pia LDN session. */
#include "hle.h"
#include "dm_lan.h"
#include "dm_nextendo.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_ldn_lock = PTHREAD_MUTEX_INITIALIZER;
static dm_lan *g_ldn;
static void *g_ldn_event;
static _Atomic int g_nifm_local;
static _Atomic int g_nifm_requested;
static _Atomic int g_ldn_protocol;

extern void h_lan_socket_forget(dm_lan *lan);

dm_lan *h_lan_ldn_instance(void) {
    pthread_mutex_lock(&g_ldn_lock);
    dm_lan *lan = g_ldn;
    pthread_mutex_unlock(&g_ldn_lock);
    return lan;
}

static int lan_trace(void) {
#ifdef DM_LAN_RELEASE
    return 0;
#else
    static _Atomic int enabled = -1;
    int value = atomic_load(&enabled);
    if (value < 0) {
        const char *trace = getenv("DM_LDN_TRACE");
        value = trace && *trace == '1';
        atomic_store(&enabled, value);
    }
    return value;
#endif
}

#define LAN_TRACE(...) do { if (lan_trace()) LOG("[lan] " __VA_ARGS__); } while (0)
#define RES_LDN_INVALID_STATE (0xCBu | (32u << 9))
#define RES_LDN_INVALID_ARG (0xCBu | (96u << 9))

enum { NACP_LOCAL_COMM_ID = 0x30b0 };

static uint64_t ldn_resolve_lcid(uint64_t lcid) {
    if (lcid != UINT64_MAX) return lcid;
    uint64_t value = 0;
    if (dm_control_read(NACP_LOCAL_COMM_ID, &value, sizeof value, NULL, 0) == 0 && value)
        return value;
    return DM_GAME_PROGRAM_ID;
}

static uint16_t ldn_normalize_config(const void *source, uint8_t *output) {
    if (!source || !output) return 1;
    memcpy(output, source, DM_LAN_NETCFG_SIZE);
    uint64_t lcid = 0;
    memcpy(&lcid, output, sizeof lcid);
    lcid = ldn_resolve_lcid(lcid);
    memcpy(output, &lcid, sizeof lcid);
    uint16_t version = 0;
    memcpy(&version, output + 20, sizeof version);
    return version ? version : 1;
}

static const void *ldn_normalize_filter(const void *filter, uint8_t *buffer) {
    if (!filter) return NULL;
    memcpy(buffer, filter, DM_LAN_FILTER_SIZE);
    uint64_t lcid = 0;
    memcpy(&lcid, buffer, sizeof lcid);
    lcid = ldn_resolve_lcid(lcid);
    memcpy(buffer, &lcid, sizeof lcid);
    return buffer;
}

static Result ldn_result(int failed) {
    return failed ? RES_LDN_INVALID_STATE : RES_OK;
}

static void ldn_changed(void *opaque) {
    (void)opaque;
    void *event = __atomic_load_n(&g_ldn_event, __ATOMIC_ACQUIRE);
    if (event) hle_signal_system_event(event);
}

static Result ldn_connect(void) {
    if (!dm_lan_enabled()) return RES_FAIL;
    pthread_mutex_lock(&g_ldn_lock);
    if (!g_ldn) {
        dm_lan_config config = {0};
#ifndef DM_LAN_RELEASE
        const char *trace = getenv("DM_LDN_TRACE");
        config.trace = trace && *trace == '1';
#endif
        g_ldn = dm_lan_create(&config, ldn_changed, NULL);
        if (!g_ldn)
            LAN_TRACE("ldn transport failed: Eglantine=%d", dm_lan_eglantine());
    }
    Result result = g_ldn ? RES_OK : RES_FAIL;
    pthread_mutex_unlock(&g_ldn_lock);
    return result;
}

static int nifm_up(void) {
    uint32_t ip = 0, mask = 0;
    if (dm_nextendo_enabled()) return 1;
    return dm_lan_enabled() && atomic_load(&g_nifm_local) && atomic_load(&g_nifm_requested) &&
           dm_lan_interface(&ip, &mask);
}

static Result nifm_ip_config(uint32_t *ip, uint32_t *mask, uint32_t *gateway) {
    uint32_t local_ip = 0, local_mask = 0;
    uint32_t test_ip = 0, test_mask = 0, test_gateway = 0;
    if (!dm_lan_eglantine() && dm_lan_test_config(&test_ip, &test_mask, &test_gateway)) {
        if (ip) *ip = htonl(test_ip);
        if (mask) *mask = htonl(test_mask);
        if (gateway) *gateway = htonl(test_gateway);
        return RES_OK;
    }
    if (!(dm_lan_enabled() || dm_nextendo_enabled()) ||
        !dm_lan_interface(&local_ip, &local_mask)) {
        if (ip) *ip = 0;
        if (mask) *mask = 0;
        if (gateway) *gateway = 0;
        return RES_FAIL;
    }
    if (ip) *ip = htonl(local_ip);
    if (mask) *mask = htonl(local_mask);
    // An Eglantine room is a wired LAN without a public gateway. Reporting
    // one makes Pia run an Internet-connectivity probe before LAN hosting.
    if (gateway) *gateway = dm_lan_eglantine()
        ? 0
        : htonl((local_ip & local_mask) | 1u);
    return RES_OK;
}

HLE_FORCE("_ZN2nn4nifm10InitializeEv", "LAN local-play nifm: initialization succeeds", Result,
          h_lan_nifm_Initialize, void) {
    LAN_TRACE("nifm Initialize");
    if (dm_lan_enabled() && dm_lan_eglantine()) (void)ldn_connect();
    return RES_OK;
}
HLE_FORCE("_ZN2nn4nifm19SetLocalNetworkModeEb", "LAN local-play nifm: remember the requested mode", void,
          h_lan_nifm_LocalMode, unsigned on) {
    atomic_store(&g_nifm_local, on & 1u);
    LAN_TRACE("nifm SetLocalNetworkMode(%u)", on & 1u);
}
HLE_FORCE("_ZN2nn4nifm20SubmitNetworkRequestEv", "LAN local-play nifm: grant the local request", void,
          h_lan_nifm_Submit, void) { atomic_store(&g_nifm_requested, 1); LAN_TRACE("nifm SubmitNetworkRequest"); }
HLE_FORCE("_ZN2nn4nifm27SubmitNetworkRequestAndWaitEv", "LAN local-play nifm: grant the local request", void,
          h_lan_nifm_SubmitWait, void) {
    atomic_store(&g_nifm_requested, 1);
    if (dm_nextendo_trace())
        LOG("[nextendo] nifm SubmitNetworkRequestAndWait");
    LAN_TRACE("nifm SubmitNetworkRequestAndWait -> %d", nifm_up());
}
HLE_FORCE("_ZN2nn4nifm20CancelNetworkRequestEv", "LAN local-play nifm: cancel the local request", void,
          h_lan_nifm_Cancel, void) { atomic_store(&g_nifm_requested, 0); LAN_TRACE("nifm CancelNetworkRequest"); }
HLE_FORCE("_ZN2nn4nifm22IsNetworkRequestOnHoldEv", "LAN local-play nifm: requests settle immediately", int,
          h_lan_nifm_OnHold, void) { LAN_TRACE("nifm IsNetworkRequestOnHold -> 0"); return 0; }
HLE_FORCE("_ZN2nn4nifm18IsNetworkAvailableEv", "LAN local-play nifm: available once local mode is requested", int,
          h_lan_nifm_Available, void) {
    static _Atomic int last = -1;
    int up = nifm_up();
    int previous = atomic_exchange(&last, up);
    if ((previous != up || previous < 0) && dm_nextendo_trace())
        LOG("[nextendo] nifm IsNetworkAvailable -> %d", up);
    return up;
}
HLE_FORCE("_ZN2nn4nifm31HandleNetworkRequestErrorResultEv", "LAN local-play nifm: no system network error screen", unsigned,
          h_lan_nifm_HandleErr, void) {
    unsigned result = nifm_up() ? RES_OK : RES_FAIL;
    LAN_TRACE("nifm HandleNetworkRequestErrorResult -> %#x", result);
    return result;
}
HLE_FORCE("_ZN2nn4nifm26GetCurrentPrimaryIpAddressEPNS_6socket6InAddrE", "LAN local-play nifm: the LAN address", Result,
          h_lan_nifm_GetIp, uint32_t *out) {
    Result result = nifm_ip_config(out, NULL, NULL);
    LAN_TRACE("nifm GetCurrentPrimaryIpAddress -> %#x", result);
    return result;
}
HLE_FORCE("_ZN2nn4nifm26GetCurrentPrimaryIpAddressEP7in_addr", "LAN local-play nifm: the LAN address (SDK 10)", Result,
          h_lan_nifm_GetIp10, uint32_t *out) { return nifm_ip_config(out, NULL, NULL); }
HLE_FORCE("_ZN2nn4nifm22GetCurrentIpConfigInfoEP7in_addrS2_S2_S2_S2_", "LAN local-play nifm: the LAN configuration", Result,
          h_lan_nifm_IpCfg, uint32_t *ip, uint32_t *mask, uint32_t *gateway, uint32_t *dns1, uint32_t *dns2) {
    Result result = nifm_ip_config(ip, mask, gateway);
    if (dns1 && dm_lan_eglantine()) *dns1 = htonl(0x01010101u);
    else if (dns1) *dns1 = gateway ? *gateway : 0;
    if (dns2 && dm_lan_eglantine()) *dns2 = htonl(0x08080808u);
    else if (dns2) *dns2 = 0;
    char ips[INET_ADDRSTRLEN] = "0.0.0.0", masks[INET_ADDRSTRLEN] = "0.0.0.0", gateways[INET_ADDRSTRLEN] = "0.0.0.0";
    if (ip && *ip) inet_ntop(AF_INET, ip, ips, sizeof ips);
    if (mask && *mask) inet_ntop(AF_INET, mask, masks, sizeof masks);
    if (gateway && *gateway) inet_ntop(AF_INET, gateway, gateways, sizeof gateways);
    LAN_TRACE("nifm GetCurrentIpConfigInfo -> %#x (%s mask %s gateway %s)",
              result, ips, masks, gateways);
    return result;
}
HLE_FORCE("_ZN2nn4nifm22GetCurrentIpConfigInfoEPNS_6socket6InAddrES3_S3_S3_S3_", "LAN local-play nifm: the LAN configuration (SDK 10)", Result,
          h_lan_nifm_IpCfg10, uint32_t *ip, uint32_t *mask, uint32_t *gateway, uint32_t *dns1, uint32_t *dns2) {
    return h_lan_nifm_IpCfg(ip, mask, gateway, dns1, dns2);
}
HLE_FORCE("_ZN2nn4nifm22GetCurrentProxySettingEPNS0_12ProxySettingE",
          "host network has no proxy",
          Result, h_lan_nifm_Proxy, void *setting) {
    if (!dm_lan_enabled() && !dm_nextendo_enabled()) return RES_FAIL;
    if (setting) memset(setting, 0, 0xaa);
    if (dm_nextendo_trace()) LOG("[nextendo] nifm GetCurrentProxySetting -> no proxy");
    return RES_OK;
}

HLE_FORCE("_ZN2nn3ldn10InitializeEv", "LAN local-play ldn: opens discovery and membership sockets", Result,
          h_lan_ldn_Initialize, void) {
    LAN_TRACE("ldn Initialize enabled=%d", dm_lan_enabled());
    if (!dm_lan_enabled()) return RES_FAIL;
    Result result = ldn_connect();
    LAN_TRACE("ldn Initialize -> %#x", result);
    return result;
}
HLE_FORCE("_ZN2nn3ldn8FinalizeEv", "LAN local-play ldn: closes its sockets", void, h_lan_ldn_Finalize, void) {
    pthread_mutex_lock(&g_ldn_lock);
    dm_lan *lan = g_ldn;
    g_ldn = NULL;
    __atomic_store_n(&g_ldn_event, NULL, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_ldn_lock);
    h_lan_socket_forget(lan);
    dm_lan_destroy(lan);
}
HLE_FORCE("_ZN2nn3ldn8GetStateEv", "LAN local-play ldn: current state", int, h_lan_ldn_State, void) {
    int state = dm_lan_state(g_ldn);
    static _Atomic int last = -1;
    if (atomic_exchange(&last, state) != state) LAN_TRACE("ldn GetState -> %d", state);
    return state;
}
HLE_FORCE("_ZN2nn3ldn22AttachStateChangeEventEPNS_2os15SystemEventTypeE", "LAN local-play ldn: auto-clearing state event", void,
          h_lan_ldn_Attach, void *event) {
    LAN_TRACE("ldn AttachStateChangeEvent(%p)", event);
    hle_bind_system_event(event, 1);
    __atomic_store_n(&g_ldn_event, event, __ATOMIC_RELEASE);
}
HLE_FORCE("_ZN2nn3ldn11OpenStationEv", "LAN local-play ldn: open station", Result, h_lan_ldn_OpenStation, void) {
    return ldn_result(dm_lan_open_station(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn12CloseStationEv", "LAN local-play ldn: close station", Result, h_lan_ldn_CloseStation, void) {
    return ldn_result(dm_lan_close_station(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn15OpenAccessPointEv", "LAN local-play ldn: open access point", Result, h_lan_ldn_OpenAP, void) {
    return ldn_result(dm_lan_open_access_point(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn16CloseAccessPointEv", "LAN local-play ldn: close access point", Result, h_lan_ldn_CloseAP, void) {
    return ldn_result(dm_lan_close_access_point(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn10DisconnectEv", "LAN local-play ldn: disconnect station", Result, h_lan_ldn_Disconnect, void) {
    return ldn_result(dm_lan_disconnect(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn14DestroyNetworkEv", "LAN local-play ldn: destroy hosted network", Result, h_lan_ldn_DestroyNetwork, void) {
    return ldn_result(dm_lan_destroy_network(g_ldn));
}
HLE_FORCE("_ZN2nn3ldn4ScanEPNS0_11NetworkInfoEPiiRKNS0_10ScanFilterEi", "LAN local-play ldn: scan", Result,
          h_lan_ldn_Scan, void *out, int *count, int capacity, const void *filter, int channel) {
    (void)channel;
    uint8_t normalized[DM_LAN_FILTER_SIZE];
    return ldn_result(dm_lan_scan(g_ldn, out, count, capacity,
                                  ldn_normalize_filter(filter, normalized)));
}
HLE_FORCE("_ZN2nn3ldn11ScanPrivateEPNS0_11NetworkInfoEPiiRKNS0_10ScanFilterEi", "LAN local-play ldn: private scan", Result,
          h_lan_ldn_ScanPrivate, void *out, int *count, int capacity, const void *filter, int channel) {
    (void)channel;
    uint8_t normalized[DM_LAN_FILTER_SIZE];
    return ldn_result(dm_lan_scan(g_ldn, out, count, capacity,
                                  ldn_normalize_filter(filter, normalized)));
}
HLE_FORCE("_ZN2nn3ldn13CreateNetworkERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_10UserConfigE", "LAN local-play ldn: create network", Result,
          h_lan_ldn_Create, const void *network, const void *security, const void *user) {
    uint8_t normalized[DM_LAN_NETCFG_SIZE];
    uint16_t version = ldn_normalize_config(network, normalized);
    return ldn_result(dm_lan_create_network(g_ldn, normalized, security, NULL, user, version));
}
HLE_FORCE("_ZN2nn3ldn20CreateNetworkPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiPKNS0_12AddressEntryE",
          "LAN local-play ldn: create private network", Result, h_lan_ldn_CreatePrivate,
          const void *network, const void *security, const void *parameter, const void *user, int version, const void *addresses) {
    (void)addresses;
    uint8_t normalized[DM_LAN_NETCFG_SIZE];
    uint16_t configured = ldn_normalize_config(network, normalized);
    return ldn_result(dm_lan_create_network(g_ldn, normalized, security, parameter, user,
                                            version > 0 ? version : configured));
}
HLE_FORCE("_ZN2nn3ldn7ConnectERKNS0_11NetworkInfoERKNS0_14SecurityConfigERKNS0_10UserConfigEiNS0_13ConnectOptionE", "LAN local-play ldn: join network", Result,
          h_lan_ldn_Connect, const void *info, const void *security, const void *user, int version, int option) {
    (void)security;
    (void)option;
    return ldn_result(dm_lan_connect(g_ldn, info, user, version));
}
HLE_FORCE("_ZN2nn3ldn14ConnectPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiNS0_13ConnectOptionE",
          "LAN local-play ldn: private join", Result, h_lan_ldn_ConnectPrivate,
          const void *network, const void *security, const void *parameter, const void *user, int version, int option) {
    (void)security;
    (void)option;
    uint8_t normalized[DM_LAN_NETCFG_SIZE];
    uint16_t configured = ldn_normalize_config(network, normalized);
    return ldn_result(dm_lan_connect_private(g_ldn, normalized, parameter, user,
                                             version > 0 ? version : configured));
}
HLE_FORCE("_ZN2nn3ldn14GetNetworkInfoEPNS0_11NetworkInfoE", "LAN local-play ldn: current network", Result,
          h_lan_ldn_GetNetworkInfo, void *out) {
    Result result = ldn_result(dm_lan_network_info(g_ldn, out));
    if (result && out) memset(out, 0, 0x480);
    return result;
}
HLE_FORCE("_ZN2nn3ldn14GetNetworkInfoEPNS0_11NetworkInfoEPNS0_16NodeLatestUpdateEi", "LAN local-play ldn: current network with node updates", Result,
          h_lan_ldn_GetNetworkInfoUpd, void *out, void *updates, int count) {
    Result result = ldn_result(dm_lan_network_info(g_ldn, out));
    if (result && out) memset(out, 0, 0x480);
    if (updates && count > 0) {
        int entries = count < 8 ? count : 8;
        memset(updates, 0, (size_t)entries * 8);
    }
    return result;
}
HLE_FORCE("_ZN2nn3ldn14GetIpv4AddressEPNS0_11Ipv4AddressEPNS0_10SubnetMaskE", "LAN local-play ldn: LAN address", Result,
          h_lan_ldn_GetIPv4, uint32_t *ip, uint32_t *mask) {
    Result result = ldn_result(dm_lan_ipv4(g_ldn, ip, mask));
    if (result && ip) *ip = 0;
    if (result && mask) *mask = 0;
    return result;
}
HLE_FORCE("_ZN2nn3ldn20GetSecurityParameterEPNS0_17SecurityParameterE", "LAN local-play ldn: security material", Result,
          h_lan_ldn_GetSecurity, void *out) {
    Result result = ldn_result(dm_lan_security_parameter(g_ldn, out));
    if (result && out) memset(out, 0, DM_LAN_SECPARAM_SIZE);
    return result;
}
HLE_FORCE("_ZN2nn3ldn16GetNetworkConfigEPNS0_13NetworkConfigE", "LAN local-play ldn: network configuration", Result,
          h_lan_ldn_GetConfig, void *out) {
    Result result = ldn_result(dm_lan_network_config(g_ldn, out));
    if (result && out) memset(out, 0, DM_LAN_NETCFG_SIZE);
    return result;
}
HLE_FORCE("_ZN2nn3ldn16SetAdvertiseDataEPKvm", "LAN local-play ldn: advertise data", Result,
          h_lan_ldn_SetAdvertise, const void *data, uint64_t size) {
    return ldn_result(dm_lan_set_advertise(g_ldn, data, size));
}
HLE_FORCE("_ZN2nn3ldn19GetDisconnectReasonEv", "LAN local-play ldn: disconnect reason", int,
          h_lan_ldn_GetReason, void) { return dm_lan_reason(g_ldn); }
HLE_FORCE("_ZN2nn3ldn20AddAcceptFilterEntryENS0_10MacAddressE", "LAN local-play ldn: accept filter recorded", Result,
          h_lan_ldn_Filter, uint64_t mac) { (void)mac; return g_ldn ? RES_OK : RES_LDN_INVALID_STATE; }
HLE_FORCE("_ZN2nn3ldn17ClearAcceptFilterEv", "LAN local-play ldn: accept filter cleared", Result,
          h_lan_ldn_ClearFilter, void) { return g_ldn ? RES_OK : RES_LDN_INVALID_STATE; }
HLE_FORCE("_ZN2nn3ldn22SetStationAcceptPolicyENS0_12AcceptPolicyE", "LAN local-play ldn: station policy", Result,
          h_lan_ldn_Policy, int policy) { return ldn_result(dm_lan_set_accept_policy(g_ldn, policy)); }
HLE_FORCE("_ZN2nn3ldn6RejectENS0_11Ipv4AddressE", "LAN local-play ldn: reject station", Result,
          h_lan_ldn_Reject, uint32_t ip) { return ldn_result(dm_lan_reject(g_ldn, ip)); }
HLE_FORCE("_ZN2nn3ldn11SetProtocolENS0_8ProtocolE", "LAN local-play ldn: remember protocol", Result,
          h_lan_ldn_SetProtocol, int protocol) { atomic_store(&g_ldn_protocol, protocol); return RES_OK; }
HLE_FORCE("_ZN2nn3ldn20MakeBroadcastAddressENS0_11Ipv4AddressENS0_10SubnetMaskE", "LAN local-play ldn: subnet broadcast", uint32_t,
          h_lan_ldn_Broadcast, uint32_t ip, uint32_t mask) { return (ip & mask) | ~mask; }
HLE_FORCE("_ZN2nn3ldn32SetWirelessControllerRestrictionENS0_29WirelessControllerRestrictionE",
          "LAN local-play ldn: accept controller restrictions in the initialized state", Result,
          h_lan_ldn_WirelessRestriction, int restriction) {
    if (restriction != 0 && restriction != 1) return RES_LDN_INVALID_ARG;
    if (!g_ldn || dm_lan_state(g_ldn) != DM_LAN_INIT) return RES_LDN_INVALID_STATE;
    return RES_OK;
}
