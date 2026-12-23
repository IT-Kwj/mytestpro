#include "dm_eglantine.h"

#include <stdio.h>
#include <stdlib.h>

int dm_launcher_probe_eglantine(const char *host, unsigned port, const char *nickname,
                                const char *password, const char *token,
                                int *error_code, char *message, unsigned long message_size) {
    int error = DM_EGLANTINE_ERROR_CONNECT;
    if (error_code) *error_code = error;
    if (message && message_size) message[0] = '\0';
    if (!host || !*host || !port) {
        if (message && message_size)
            snprintf(message, message_size, "%s", dm_eglantine_error_message_zh(error));
        return -1;
    }
    dm_eglantine *room = dm_eglantine_join(host, (uint16_t)port, nickname,
                                           password, token, NULL, NULL);
    if (!room) {
        if (message && message_size)
            snprintf(message, message_size, "%s", dm_eglantine_error_message_zh(error));
        return -1;
    }
    const char *configured = getenv("DM_EGLANTINE_PROBE_TIMEOUT_MS");
    char *end = NULL;
    long timeout = configured ? strtol(configured, &end, 10) : 10000;
    if (!configured || !end || *end || timeout < 1000 || timeout > 30000) timeout = 10000;
    int joined = dm_eglantine_wait_joined(room, (int)timeout);
    if (!joined) {
        uint32_t ip = dm_eglantine_fake_ip(room);
        if (message && message_size)
            snprintf(message, message_size, "连接成功 · 192.168.%u.%u",
                     (ip >> 8) & 255u, ip & 255u);
        if (error_code) *error_code = DM_EGLANTINE_ERROR_NONE;
        dm_eglantine_destroy(room);
        return 0;
    }
    error = dm_eglantine_error(room);
    if (error == DM_EGLANTINE_ERROR_NONE) error = DM_EGLANTINE_ERROR_CONNECT;
    if (error_code) *error_code = error;
    if (message && message_size)
        snprintf(message, message_size, "%s", dm_eglantine_error_message_zh(error));
    dm_eglantine_destroy(room);
    return -1;
}
