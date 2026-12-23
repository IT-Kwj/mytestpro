/* Link stubs for the optional overlay hooks when Nextendo is not part of a LAN build. */

#include <stdint.h>

typedef struct {
    unsigned lobby_count;
    unsigned player_count;
    char categories[1024];
} DmNextendoLiveStatus;

int dm_nextendo_online_players_json(const char *api_base, const char *client_id,
                                    uint64_t program_id, unsigned *out) {
    (void)api_base; (void)client_id; (void)program_id;
    if (out) *out = 0;
    return 0;
}

int dm_nextendo_live_status_json(const char *api_base, const char *client_id,
                                 const char *title_id, uint64_t program_id,
                                 DmNextendoLiveStatus *out) {
    (void)api_base; (void)client_id; (void)title_id; (void)program_id; (void)out;
    return 0;
}

