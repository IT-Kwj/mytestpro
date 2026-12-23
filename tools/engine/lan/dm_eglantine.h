#pragma once

#include <stddef.h>
#include <stdint.h>

enum {
    DM_EGLANTINE_IDLE,
    DM_EGLANTINE_CONNECTING,
    DM_EGLANTINE_WAITING,
    DM_EGLANTINE_JOINED,
    DM_EGLANTINE_LOST,
    DM_EGLANTINE_ERROR,
};

enum {
    DM_EGLANTINE_ERROR_NONE,
    DM_EGLANTINE_ERROR_CONNECT,
    DM_EGLANTINE_ERROR_NAME_COLLISION,
    DM_EGLANTINE_ERROR_IP_COLLISION,
    DM_EGLANTINE_ERROR_VERSION,
    DM_EGLANTINE_ERROR_PASSWORD,
    DM_EGLANTINE_ERROR_ROOM_FULL,
    DM_EGLANTINE_ERROR_LOST,
    DM_EGLANTINE_ERROR_KICKED,
    DM_EGLANTINE_ERROR_BANNED,
    DM_EGLANTINE_ERROR_PROTOCOL,
};

typedef struct {
    uint32_t ip;              /* host byte order */
    uint16_t port;            /* host byte order */
    uint8_t family;           /* Eglantine Domain enum */
    uint8_t protocol;         /* Eglantine Protocol enum */
} dm_eglantine_endpoint;

typedef struct {
    void (*state_changed)(void *opaque, int state);
    void (*ldn_packet)(void *opaque, uint8_t type, uint32_t local_ip, uint32_t remote_ip,
                       int broadcast, const uint8_t *data, size_t size);
    void (*proxy_packet)(void *opaque, const dm_eglantine_endpoint *local,
                         const dm_eglantine_endpoint *remote, int broadcast,
                         const uint8_t *data, size_t size);
} dm_eglantine_callbacks;

typedef struct dm_eglantine dm_eglantine;

dm_eglantine *dm_eglantine_join(const char *host, uint16_t port, const char *nickname,
                                const char *password, const char *token,
                                const dm_eglantine_callbacks *callbacks, void *opaque);
void dm_eglantine_destroy(dm_eglantine *room);

int dm_eglantine_wait_joined(dm_eglantine *room, int timeout_ms);
int dm_eglantine_state(dm_eglantine *room);
int dm_eglantine_error(dm_eglantine *room);
const char *dm_eglantine_error_message(dm_eglantine *room);
const char *dm_eglantine_error_message_zh(int error);
int dm_eglantine_joined(dm_eglantine *room);
uint32_t dm_eglantine_fake_ip(dm_eglantine *room);

int dm_eglantine_set_game_info(dm_eglantine *room, const char *name, uint64_t id,
                               uint32_t version);
int dm_eglantine_send_ldn(dm_eglantine *room, uint8_t type, uint32_t local_ip,
                          uint32_t remote_ip, int broadcast, const void *data, size_t size);
int dm_eglantine_send_proxy(dm_eglantine *room, const dm_eglantine_endpoint *local,
                            const dm_eglantine_endpoint *remote, int broadcast,
                            const void *data, size_t size);

