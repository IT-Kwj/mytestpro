#pragma once

#include <stddef.h>
#include <stdint.h>

#define DM_LAN_INFO_SIZE 0x480
#define DM_LAN_NODE_SIZE 0x40
#define DM_LAN_FILTER_SIZE 0x60
#define DM_LAN_NETCFG_SIZE 0x20
#define DM_LAN_SECCONF_SIZE 0x44
#define DM_LAN_USERCONF_SIZE 0x30
#define DM_LAN_SECPARAM_SIZE 0x20

enum {
    DM_LAN_NONE,
    DM_LAN_INIT,
    DM_LAN_AP,
    DM_LAN_AP_CREATED,
    DM_LAN_STA,
    DM_LAN_STA_CONNECTED,
    DM_LAN_ERROR,
};

typedef void (*dm_lan_notify_fn)(void *opaque);
typedef void (*dm_lan_proxy_fn)(void *opaque, uint32_t local_ip, uint16_t local_port,
                                uint32_t remote_ip, uint16_t remote_port,
                                uint8_t family, uint8_t protocol, int broadcast,
                                const uint8_t *data, size_t size);

typedef struct {
    int active;
    int connected;
    int error;
    uint32_t fake_ip;
} dm_lan_room_status;

typedef struct {
    uint32_t ip;              /* host byte order; 0 chooses the Wi-Fi/Ethernet address */
    uint32_t mask;            /* host byte order */
    uint16_t port;            /* 0 chooses 11452 */
    uint16_t connect_port;    /* host port when the local bind port differs (tests); 0 uses port */
    uint32_t peers[8];        /* optional unicast scan targets, host byte order */
    int peer_count;
    int trace;
} dm_lan_config;

typedef struct dm_lan dm_lan;

int dm_lan_enabled(void);
int dm_lan_eglantine(void);
int dm_lan_last_error(dm_lan *lan);
void dm_lan_room_status_get(dm_lan_room_status *status);
int dm_lan_interface(uint32_t *ip, uint32_t *mask);
#ifdef DM_LAN_RELEASE
static inline int dm_lan_test_instance(void) { return -1; }
static inline int dm_lan_test_config(uint32_t *ip, uint32_t *mask, uint32_t *gateway) {
    (void)ip; (void)mask; (void)gateway;
    return 0;
}
#else
int dm_lan_test_instance(void);
int dm_lan_test_config(uint32_t *ip, uint32_t *mask, uint32_t *gateway);
int dm_lan_test_udp_bound_address(dm_lan *lan, uint32_t *ip, uint16_t *port);
#endif
uint64_t dm_lan_identity_u64(uint64_t salt);
dm_lan *dm_lan_create(const dm_lan_config *config, dm_lan_notify_fn notify, void *opaque);
void dm_lan_destroy(dm_lan *lan);
void *dm_lan_eglantine_room(dm_lan *lan);
int dm_lan_set_proxy_handler(dm_lan *lan, dm_lan_proxy_fn handler, void *opaque);
int dm_lan_send_proxy(dm_lan *lan, uint32_t local_ip, uint16_t local_port,
                      uint32_t remote_ip, uint16_t remote_port, uint8_t protocol,
                      int broadcast, const void *data, size_t size);

int dm_lan_state(dm_lan *lan);
int dm_lan_reason(dm_lan *lan);
int dm_lan_open_access_point(dm_lan *lan);
int dm_lan_close_access_point(dm_lan *lan);
int dm_lan_open_station(dm_lan *lan);
int dm_lan_close_station(dm_lan *lan);
int dm_lan_disconnect(dm_lan *lan);
int dm_lan_destroy_network(dm_lan *lan);

int dm_lan_create_network(dm_lan *lan, const void *network_config, const void *security_config,
                          const void *security_parameter, const void *user_config, int version);
int dm_lan_connect(dm_lan *lan, const void *network_info, const void *user_config, int version);
int dm_lan_connect_private(dm_lan *lan, const void *network_config, const void *security_parameter,
                           const void *user_config, int version);
int dm_lan_scan(dm_lan *lan, void *network_info, int *count, int capacity, const void *filter);

int dm_lan_network_info(dm_lan *lan, void *network_info);
int dm_lan_ipv4(dm_lan *lan, uint32_t *ip, uint32_t *mask);
int dm_lan_security_parameter(dm_lan *lan, void *parameter);
int dm_lan_network_config(dm_lan *lan, void *config);
int dm_lan_set_advertise(dm_lan *lan, const void *data, uint64_t size);
int dm_lan_reject(dm_lan *lan, uint32_t ip);
int dm_lan_set_accept_policy(dm_lan *lan, int policy);

/* Packet encoding is exposed for the host-only tests. */
size_t dm_lan_packet_encode(uint8_t *out, size_t capacity, uint8_t type, const void *body, size_t size);
size_t dm_lan_packet_decode(const uint8_t *packet, size_t size, uint8_t *type, const uint8_t **body, size_t *body_size);
size_t dm_lan_packet_decode_into(const uint8_t *packet, size_t size, uint8_t *type,
                                 const uint8_t **body, size_t *body_size,
                                 uint8_t *scratch, size_t scratch_size);

