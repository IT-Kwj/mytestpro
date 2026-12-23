#import <Foundation/Foundation.h>

#include "../dm_nextendo_auth.h"

#include <stdio.h>

int main(int argc, char **argv) {
    @autoreleasepool {
        const char *origin = argc > 1 ? argv[1] : "https://nextendo.network";
        const char *client = argc > 2 ? argv[2] : "nxc_JnaoSYVa9pPj";
        const char *title = argc > 3 ? argv[3] : "0400C3F00006E000";
        char reply[DM_NEXTENDO_AUTH_JSON_SIZE];
        if (dm_nextendo_auth_status_json(
                origin, client, title, reply, sizeof reply))
            return 1;
        puts(reply);
    }
    return 0;
}
