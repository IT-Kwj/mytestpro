#import <Foundation/Foundation.h>

#include "../dm_nextendo_auth.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    @autoreleasepool {
        const char *origin = argc > 1 ? argv[1] : "https://nextendo.network";
        const char *client = argc > 2 ? argv[2] : "nxc_JnaoSYVa9pPj";
        const char *title = argc > 3 ? argv[3] : "0400C3F00006E000";
        uint64_t program_id = 0x0400C3F00006E000ull;
        if (argc > 4) program_id = strtoull(argv[4], NULL, 0);
        dm_nextendo_live_status status = {0};
        if (!dm_nextendo_live_status_json(
                origin, client, title, program_id, &status)) {
            fputs("live status unavailable\n", stderr);
            return 1;
        }
        printf("lobbies=%u players=%u categories=%s\n",
               status.lobby_count, status.player_count, status.categories);
    }
    return 0;
}
