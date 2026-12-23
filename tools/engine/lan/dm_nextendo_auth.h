#pragma once

#include <stddef.h>

#define DM_NEXTENDO_AUTH_JSON_SIZE 65536

/*
 * Nextendo account helpers used by the Mac launcher and the host.
 *
 * The refresh token stays in Keychain. Access and game tokens stay in memory
 * except while prepare_json() hands a short-lived game session to the host.
 * Callers must never write that JSON to a log.
 */
int dm_nextendo_auth_login_json(const char *api_base, const char *client_id,
                                const char *title_id, char *out, size_t capacity);
int dm_nextendo_auth_status_json(const char *api_base, const char *client_id,
                                 const char *title_id, char *out, size_t capacity);
int dm_nextendo_auth_prepare_json(const char *api_base, const char *client_id,
                                  const char *title_id, const char *output_dir,
                                  char *out, size_t capacity);
int dm_nextendo_auth_logout_json(const char *api_base, const char *client_id,
                                 const char *title_id, char *out, size_t capacity);

/*
 * Public Nextendo player count for one program ID. body() parses a cached
 * /api/online-counts response; json() fetches it synchronously.
 */
int dm_nextendo_online_players_body(const char *body, uint64_t program_id,
                                    unsigned *out);
int dm_nextendo_online_players_json(const char *api_base, const char *client_id,
                                    uint64_t program_id, unsigned *out);

typedef struct {
    unsigned lobby_count;
    unsigned player_count;
    char categories[1024];
} dm_nextendo_live_status;

/*
 * Authenticated /api/status/live details for one program ID. body() parses a
 * captured response; json() refreshes/caches the access token and fetches it.
 */
int dm_nextendo_live_status_body(const char *body, uint64_t program_id,
                                 dm_nextendo_live_status *out);
int dm_nextendo_live_status_json(const char *api_base, const char *client_id,
                                 const char *title_id, uint64_t program_id,
                                 dm_nextendo_live_status *out);
