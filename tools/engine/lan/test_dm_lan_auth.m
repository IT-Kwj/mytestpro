#import <Foundation/Foundation.h>

#include "dm_lan_auth.h"

#include <assert.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2 || !argv[1][0]) {
        puts("skip dm_lan_auth (set DM_LAN_AUTH_TEST_TOKEN)");
        return 0;
    }
    char result[DM_LAN_AUTH_JSON_SIZE];
    assert(dm_lan_auth_validate_token(argv[1], "0400C3F00006E000",
        "no-lag-kart-1.8.0-lan", NULL, result, sizeof result) == 0);
    const char *device = argc >= 3 ? argv[2] : "dev_test";
    assert(dm_lan_auth_validate_token(argv[1], "0400C3F00006E000",
        "no-lag-kart-1.8.0-lan", device, result, sizeof result) == 0);
    NSData *data = [@(result) dataUsingEncoding:NSUTF8StringEncoding];
    NSDictionary *value = [NSJSONSerialization JSONObjectWithData:data
        options:0 error:nil];
    assert([value[@"active"] boolValue]);
    assert([value[@"game_id"] isEqual:@"0400C3F00006E000"]);
    puts("ok dm_lan_auth");
    return 0;
}
