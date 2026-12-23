#import <Foundation/Foundation.h>

#include "dm_nextendo_auth.h"

#include <assert.h>
#include <string.h>

int main(void) {
    @autoreleasepool {
        char out[DM_NEXTENDO_AUTH_JSON_SIZE];
        assert(dm_nextendo_auth_login_json("https://nextendo.network", "", "test-title",
                                           out, sizeof out) == 0);
        assert(strstr(out, "\"state\":\"error\""));
        assert(strstr(out, "客户端尚未配置"));

        assert(dm_nextendo_auth_status_json("https://nextendo.network", "nxc_test",
                                            "hermit-nextendo-test-no-login",
                                            out, sizeof out) == 0);
        assert(strstr(out, "\"state\":\"unlinked\""));

        assert(dm_nextendo_auth_logout_json("https://nextendo.network", "nxc_test",
                                            "hermit-nextendo-test-no-login",
                                            out, sizeof out) == 0);
        assert(strstr(out, "\"state\":\"unlinked\""));

        unsigned players = 0;
        const char counts[] =
            "{\"counts\":{\"0400c3f00006e000\":7},"
            "\"noms\":{\"0400c3f00006e000\":\"Mario Kart World\"}}";
        assert(dm_nextendo_online_players_body(
            counts, 0x0400C3F00006E000ull, &players));
        assert(players == 7);
        const char grouped[] =
            "{\"counts\":{\"0100A3D008C5C000\":2,\"01008F6008C5E000\":3},"
            "\"jeux\":[{\"nom\":\"Pokemon Scarlet and Violet\","
            "\"titres\":[\"0100A3D008C5C000\",\"01008F6008C5E000\"],"
            "\"joueurs\":12}]}";
        assert(dm_nextendo_online_players_body(
            grouped, 0x01008F6008C5E000ull, &players));
        assert(players == 12);
        assert(dm_nextendo_online_players_body(
            counts, 0x0400C3F00006E001ull, &players));
        assert(players == 0);

        const char live[] =
            "{\"games\":[{\"titles\":[\"0400c3f00006e000\"],"
            "\"players\":[{},{}],"
            "\"lobbies\":[{\"mode\":\"50cc\"},{\"cc\":100},"
            "{\"settings\":{\"game_mode\":\"survival\"}}]}]}";
        dm_nextendo_live_status status = {0};
        assert(dm_nextendo_live_status_body(
            live, 0x0400C3F00006E000ull, &status));
        assert(status.lobby_count == 3);
        assert(status.player_count == 2);
        assert(strstr(status.categories, "50cc"));
        assert(strstr(status.categories, "100cc"));
        assert(strstr(status.categories, "生存"));

        puts("ok dm_nextendo_auth");
    }
    return 0;
}
