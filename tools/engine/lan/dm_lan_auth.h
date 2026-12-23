#pragma once

#include <stddef.h>

#define DM_LAN_AUTH_JSON_SIZE 16384

enum {
    DM_LAN_AUTH_CAP_DIRECT = 1,
    DM_LAN_AUTH_CAP_EGLANTINE = 2,
    DM_LAN_AUTH_CAP_NEXTENDO = 4,
};

/*
 * Synchronous helpers used by the launcher. Each writes one JSON object to
 * out. The private device key stays in Keychain and the Session Grant is
 * returned only by dm_lan_auth_start_json().
 */
int dm_lan_auth_refresh_json(const char *api_base, const char *game_id,
                             const char *build_family, const char *display_name,
                             char *out, size_t capacity);
int dm_lan_auth_start_json(const char *api_base, const char *game_id,
                           const char *build_family, char *out, size_t capacity);

/*
 * Host-side gate. dm_lan_enabled() calls this weakly, so host-only transport
 * tests still link without Foundation or Security.
 */
#if defined(__GNUC__)
extern int dm_lan_auth_host_enabled(void) __attribute__((weak));
#else
int dm_lan_auth_host_enabled(void);
#endif
int dm_lan_auth_mode_allowed(int eglantine);
int dm_lan_auth_capability_allowed(int capability);

/* Exposed for the host-side token verifier test. expected_device_id may be NULL. */
int dm_lan_auth_validate_token(const char *token, const char *game_id,
                               const char *build_family,
                               const char *expected_device_id,
                               char *out, size_t capacity);
