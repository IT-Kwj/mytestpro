#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#import <CommonCrypto/CommonDigest.h>

#include "dm_nextendo_auth.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static NSString *const kService = @"org.nxnative.nextendo.v2";
static NSString *const kScopes = @"identity friends presence game.matchmaking";
static NSString *const kCallbackPath = @"/callback";
static const int kLoginTimeoutSeconds = 5 * 60;

static NSDictionary *refresh_tokens(NSString *origin, NSString *client_id,
                                    NSString *title_id, NSString **message);

static int write_json(NSDictionary *value, char *out, size_t capacity) {
    if (!value || !out || !capacity) return -1;
    NSData *data = [NSJSONSerialization dataWithJSONObject:value options:0 error:nil];
    if (!data || data.length + 1 > capacity) return -1;
    memcpy(out, data.bytes, data.length);
    out[data.length] = 0;
    return 0;
}

static int write_error(const char *message, char *out, size_t capacity) {
    return write_json(@{
        @"state": @"error",
        @"message": message && *message ? @(message) : @"Nextendo 请求失败",
    }, out, capacity);
}

static NSString *trim_slash(NSString *value) {
    NSString *s = value ?: @"";
    while (s.length > 1 && [s hasSuffix:@"/"]) s = [s substringToIndex:s.length - 1];
    return s;
}

static BOOL valid_origin(NSString *value) {
    NSURLComponents *url = [NSURLComponents componentsWithString:value ?: @""];
    if (![url.scheme isEqual:@"https"] && ![url.scheme isEqual:@"http"]) return NO;
    NSString *host = url.host.lowercaseString;
    if ([host isEqual:@"127.0.0.1"] || [host isEqual:@"::1"]) return YES;
    return [host hasSuffix:@".nextendo.network"] || [host isEqual:@"nextendo.network"];
}

static NSString *resolved_ipv4(NSString *host) {
    if (!host.length) return @"";
    char node[256];
    if (![host getCString:node maxLength:sizeof node encoding:NSUTF8StringEncoding])
        return @"";
    struct addrinfo hints = {
        .ai_family = AF_INET,
        .ai_socktype = SOCK_STREAM,
    };
    struct addrinfo *result = NULL;
    if (getaddrinfo(node, NULL, &hints, &result) || !result) return @"";
    char address[INET_ADDRSTRLEN] = "";
    const struct sockaddr_in *ipv4 = (const struct sockaddr_in *)result->ai_addr;
    const char *text = inet_ntop(AF_INET, &ipv4->sin_addr,
                                 address, sizeof address);
    freeaddrinfo(result);
    return text ? @(address) : @"";
}

static NSString *percent_encode(NSString *value) {
    NSCharacterSet *allowed = [NSCharacterSet
        characterSetWithCharactersInString:
            @"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~"];
    return [value stringByAddingPercentEncodingWithAllowedCharacters:allowed] ?: @"";
}

static NSString *form(NSArray<NSArray<NSString *> *> *pairs) {
    NSMutableArray<NSString *> *parts = [NSMutableArray arrayWithCapacity:pairs.count];
    for (NSArray<NSString *> *pair in pairs) {
        if (pair.count != 2) continue;
        [parts addObject:[NSString stringWithFormat:@"%@=%@",
                          percent_encode(pair[0]), percent_encode(pair[1])]];
    }
    return [parts componentsJoinedByString:@"&"];
}

static NSString *base64url(NSData *data) {
    NSString *value = [data base64EncodedStringWithOptions:0];
    value = [value stringByReplacingOccurrencesOfString:@"+" withString:@"-"];
    value = [value stringByReplacingOccurrencesOfString:@"/" withString:@"_"];
    return [value stringByTrimmingCharactersInSet:
        [NSCharacterSet characterSetWithCharactersInString:@"="]];
}

static NSData *random_data(size_t length) {
    NSMutableData *data = [NSMutableData dataWithLength:length];
    if (SecRandomCopyBytes(kSecRandomDefault, length, data.mutableBytes) != errSecSuccess)
        arc4random_buf(data.mutableBytes, length);
    return data;
}

static NSString *random_text(size_t length) {
    return base64url(random_data(length));
}

static NSString *pkce_challenge(NSString *verifier) {
    NSData *source = [verifier dataUsingEncoding:NSUTF8StringEncoding];
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(source.bytes, (CC_LONG)source.length, digest);
    return base64url([NSData dataWithBytes:digest length:sizeof digest]);
}

static NSString *url_decode(NSString *value) {
    NSString *plus = [value stringByReplacingOccurrencesOfString:@"+" withString:@" "];
    return [plus stringByRemovingPercentEncoding] ?: plus;
}

static NSDictionary<NSString *, NSString *> *callback_values(NSString *target) {
    NSRange question = [target rangeOfString:@"?"];
    if (question.location == NSNotFound) return @{};
    NSString *query = [target substringFromIndex:NSMaxRange(question)];
    NSMutableDictionary<NSString *, NSString *> *values = [NSMutableDictionary dictionary];
    for (NSString *pair in [query componentsSeparatedByString:@"&"]) {
        NSRange equals = [pair rangeOfString:@"="];
        if (equals.location == NSNotFound) continue;
        NSString *key = url_decode([pair substringToIndex:equals.location]);
        NSString *value = url_decode([pair substringFromIndex:NSMaxRange(equals)]);
        if (key.length) values[key] = value;
    }
    return values;
}

static NSDictionary *http_json(NSString *url_text, NSString *method,
                               NSString *bearer, NSString *client_id, NSString *content_type,
                               NSData *body, long *http_status, NSString **message,
                               int timeout_seconds) {
    NSURL *url = [NSURL URLWithString:url_text];
    if (!url) {
        if (message) *message = @"Nextendo 地址无效";
        return nil;
    }
    NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    int timeout = timeout_seconds > 0 ? timeout_seconds : 20;
    config.timeoutIntervalForRequest = timeout;
    config.timeoutIntervalForResource = timeout;
    NSURLSession *session = [NSURLSession sessionWithConfiguration:config];
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod = method ?: @"GET";
    [request setValue:@"application/json" forHTTPHeaderField:@"Accept"];
    [request setValue:@"Hermit/1 Nextendo" forHTTPHeaderField:@"User-Agent"];
    if (bearer.length) [request setValue:[@"Bearer " stringByAppendingString:bearer]
                      forHTTPHeaderField:@"Authorization"];
    if (client_id.length) [request setValue:client_id
                         forHTTPHeaderField:@"X-Nextendo-Client-Id"];
    if (body) {
        request.HTTPBody = body;
        if (content_type.length) [request setValue:content_type forHTTPHeaderField:@"Content-Type"];
    }
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block NSData *reply = nil;
    __block NSURLResponse *response = nil;
    __block NSError *failure = nil;
    NSURLSessionDataTask *task = [session dataTaskWithRequest:request
        completionHandler:^(NSData *data, NSURLResponse *r, NSError *e) {
            reply = data;
            response = r;
            failure = e;
            dispatch_semaphore_signal(done);
        }];
    [task resume];
    if (dispatch_semaphore_wait(done,
            dispatch_time(DISPATCH_TIME_NOW, (int64_t)(timeout + 2) * NSEC_PER_SEC))) {
        [task cancel];
        [session invalidateAndCancel];
        if (message) *message = @"连接 Nextendo 超时";
        return nil;
    }
    [session finishTasksAndInvalidate];
    long status = [(NSHTTPURLResponse *)response statusCode];
    if (http_status) *http_status = status;
    NSDictionary *json = nil;
    if (reply.length) {
        id value = [NSJSONSerialization JSONObjectWithData:reply options:0 error:nil];
        if ([value isKindOfClass:NSDictionary.class]) json = value;
    }
    if (status >= 200 && status < 300 && [json isKindOfClass:NSDictionary.class]) return json;
    NSString *detail = [json[@"error"] isKindOfClass:NSString.class] ? json[@"error"] :
                       [json[@"message"] isKindOfClass:NSString.class] ? json[@"message"] : nil;
    if (!detail.length && failure) detail = failure.localizedDescription;
    if (!detail.length && status) detail = [NSString stringWithFormat:@"Nextendo 返回 HTTP %ld", status];
    if (!detail.length) detail = @"Nextendo 返回了无效响应";
    if (message) *message = detail;
    return nil;
}

static NSDictionary *json_post(NSString *origin, NSString *path, NSString *body,
                               NSString *client_id, long *status, NSString **message) {
    return http_json([origin stringByAppendingString:path], @"POST", nil, client_id,
                     @"application/x-www-form-urlencoded",
                     [body dataUsingEncoding:NSUTF8StringEncoding], status, message, 20);
}

static NSDictionary *json_get(NSString *origin, NSString *path, NSString *bearer,
                              NSString *client_id, long *status, NSString **message) {
    return http_json([origin stringByAppendingString:path], @"GET", bearer, client_id,
                     nil, nil, status, message, 20);
}

static uint64_t count_title_id(id value) {
    if ([value isKindOfClass:NSNumber.class])
        return [(NSNumber *)value unsignedLongLongValue];
    if (![value isKindOfClass:NSString.class]) return 0;
    NSScanner *scanner = [NSScanner scannerWithString:(NSString *)value];
    unsigned long long parsed = 0;
    return [scanner scanHexLongLong:&parsed] && scanner.isAtEnd ? parsed : 0;
}

int dm_nextendo_online_players_body(const char *body, uint64_t program_id,
                                    unsigned *out) {
    if (!body || !*body || !program_id) return 0;
    @autoreleasepool {
        NSData *data = [@(body) dataUsingEncoding:NSUTF8StringEncoding];
        id root = data.length ?
            [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        if (![root isKindOfClass:NSDictionary.class]) return 0;
        NSDictionary *json = root;
        NSArray *games = [json[@"jeux"] isKindOfClass:NSArray.class]
            ? json[@"jeux"] : @[];
        for (id entry in games) {
            if (![entry isKindOfClass:NSDictionary.class]) continue;
            NSArray *titles = entry[@"titres"];
            if (![titles isKindOfClass:NSArray.class]) continue;
            BOOL matches = NO;
            for (id title in titles)
                if (count_title_id(title) == program_id) {
                    matches = YES;
                    break;
                }
            if (!matches) continue;
            id players = entry[@"joueurs"];
            unsigned value = [players isKindOfClass:NSNumber.class]
                ? [(NSNumber *)players unsignedIntValue] : 0;
            if (out) *out = value;
            return 1;
        }
        NSDictionary *counts = [json[@"counts"] isKindOfClass:NSDictionary.class]
            ? json[@"counts"] : nil;
        for (id key in counts) {
            if (count_title_id(key) != program_id) continue;
            id players = counts[key];
            unsigned value = [players isKindOfClass:NSNumber.class]
                ? [(NSNumber *)players unsignedIntValue] : 0;
            if (out) *out = value;
            return 1;
        }
        if (out) *out = 0;
        return 1;
    }
}

int dm_nextendo_online_players_json(const char *api_base, const char *client_id,
                                    uint64_t program_id, unsigned *out) {
    if (!api_base || !*api_base || !client_id || !*client_id || !program_id)
        return 0;
    @autoreleasepool {
        NSString *origin = trim_slash(@(api_base));
        if (!valid_origin(origin)) return 0;
        NSString *message = nil;
        long status = 0;
        NSDictionary *json = http_json(
            [origin stringByAppendingString:@"/api/online-counts"],
            @"GET", nil, @(client_id), nil, nil, &status, &message, 5);
        if (!json) return 0;
        NSData *data = [NSJSONSerialization dataWithJSONObject:json options:0 error:nil];
        char *body = data.length ? malloc(data.length + 1) : NULL;
        if (!body) return 0;
        memcpy(body, data.bytes, data.length);
        body[data.length] = 0;
        int result = dm_nextendo_online_players_body(body, program_id, out);
        free(body);
        return result;
    }
}

static NSDictionary *live_entry_for_title(NSDictionary *root, uint64_t program_id) {
    id games = root[@"games"];
    if ([games isKindOfClass:NSArray.class]) {
        for (id entry in (NSArray *)games) {
            if (![entry isKindOfClass:NSDictionary.class]) continue;
            NSArray *titles = ((NSDictionary *)entry)[@"titles"];
            if (![titles isKindOfClass:NSArray.class]) continue;
            for (id title in titles)
                if (count_title_id(title) == program_id)
                    return entry;
        }
        return nil;
    }
    if ([games isKindOfClass:NSDictionary.class]) {
        for (id key in (NSDictionary *)games) {
            id entry = ((NSDictionary *)games)[key];
            if (![entry isKindOfClass:NSDictionary.class]) continue;
            NSArray *titles = ((NSDictionary *)entry)[@"titles"];
            if ([titles isKindOfClass:NSArray.class]) {
                for (id title in titles)
                    if (count_title_id(title) == program_id)
                        return entry;
            }
            if (count_title_id(key) == program_id)
                return entry;
        }
    }
    return nil;
}

static void debug_live_keys(NSDictionary *game) {
    const char *enabled = getenv("DM_NEXTENDO_LIVE_DEBUG");
    if (!enabled || strcmp(enabled, "1")) return;
    NSMutableArray<NSString *> *game_keys =
        [NSMutableArray arrayWithArray:[game.allKeys sortedArrayUsingSelector:@selector(compare:)]];
    fprintf(stderr, "[nextendo] live game keys: %s\n",
            [[game_keys componentsJoinedByString:@", "] UTF8String]);
    NSArray *lobbies = [game[@"lobbies"] isKindOfClass:NSArray.class]
        ? game[@"lobbies"] : @[];
    for (NSUInteger i = 0; i < lobbies.count; i++) {
        id lobby = lobbies[i];
        if (![lobby isKindOfClass:NSDictionary.class]) continue;
        NSArray *keys = [((NSDictionary *)lobby).allKeys
            sortedArrayUsingSelector:@selector(compare:)];
        fprintf(stderr, "[nextendo] live lobby %lu keys: %s\n",
                (unsigned long)i,
                [[keys componentsJoinedByString:@", "] UTF8String]);
        for (NSString *key in @[@"count", @"kind", @"max", @"mode", @"state"]) {
            id value = ((NSDictionary *)lobby)[key];
            if ([value isKindOfClass:NSString.class] ||
                [value isKindOfClass:NSNumber.class])
                fprintf(stderr, "[nextendo] live lobby %lu %s=%s\n",
                        (unsigned long)i, key.UTF8String,
                        [value description].UTF8String);
        }
        for (id key in keys) {
            id value = ((NSDictionary *)lobby)[key];
            if (![value isKindOfClass:NSDictionary.class]) continue;
            NSArray *nested = [((NSDictionary *)value).allKeys
                sortedArrayUsingSelector:@selector(compare:)];
            fprintf(stderr, "[nextendo] live lobby %lu.%s keys: %s\n",
                    (unsigned long)i, [key UTF8String],
                    [[nested componentsJoinedByString:@", "] UTF8String]);
        }
    }
}

static NSString *live_category_for_lobby(NSDictionary *lobby) {
    static NSArray<NSString *> *const keys = @[
        @"mode", @"type", @"category", @"rule", @"rule_set", @"ruleSet",
        @"cc", @"engine_class", @"engineClass", @"class", @"room_type",
        @"roomType", @"lobby_type", @"lobbyType", @"game_mode", @"gameMode",
        @"match_type", @"matchType",
    ];
    NSMutableArray<NSDictionary *> *objects = [NSMutableArray arrayWithObject:lobby];
    for (NSString *container in @[@"settings", @"rules", @"options", @"details"]) {
        id nested = lobby[container];
        if ([nested isKindOfClass:NSDictionary.class])
            [objects addObject:nested];
    }
    for (NSDictionary *object in objects) {
        for (NSString *key in keys) {
            id value = object[key];
            if ([value isKindOfClass:NSString.class]) {
                NSString *text = [(NSString *)value
                    stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
                if (text.length) return text;
            }
            if ([value isKindOfClass:NSNumber.class]) {
                NSNumber *number = value;
                if (number == (id)kCFBooleanTrue || number == (id)kCFBooleanFalse)
                    continue;
                return [key isEqualToString:@"cc"]
                    ? [NSString stringWithFormat:@"%@cc", number]
                    : number.stringValue;
            }
        }
    }
    return nil;
}

static NSString *live_category_name(NSString *raw) {
    NSString *lower = raw.lowercaseString;
    if ([lower containsString:@"survival"]) return @"生存";
    if ([lower containsString:@"battle"]) return @"对战";
    if ([lower containsString:@"race"]) return @"竞速";
    return raw;
}

static NSString *live_state_name(id raw) {
    if (![raw isKindOfClass:NSString.class]) return nil;
    NSString *text = [(NSString *)raw lowercaseString];
    if ([text isEqualToString:@"open"]) return @"开放";
    if ([text isEqualToString:@"playing"] || [text isEqualToString:@"in_progress"] ||
        [text isEqualToString:@"racing"])
        return @"比赛中";
    if ([text isEqualToString:@"full"]) return @"已满";
    if ([text isEqualToString:@"closed"]) return @"已关闭";
    return raw;
}

static NSString *live_lobby_detail(NSDictionary *lobby) {
    NSString *category = live_category_for_lobby(lobby);
    if (!category.length) return nil;
    NSMutableArray<NSString *> *parts =
        [NSMutableArray arrayWithObject:live_category_name(category)];
    NSString *state = live_state_name(lobby[@"state"]);
    if (!state.length && [lobby[@"settings"] isKindOfClass:NSDictionary.class])
        state = live_state_name(((NSDictionary *)lobby[@"settings"])[@"state"]);
    if (state.length) [parts addObject:state];
    id count = lobby[@"count"];
    id maximum = lobby[@"max"];
    if ([count isKindOfClass:NSNumber.class] &&
        [maximum isKindOfClass:NSNumber.class])
        [parts addObject:[NSString stringWithFormat:@"%@/%@", count, maximum]];
    return [parts componentsJoinedByString:@" · "];
}

int dm_nextendo_live_status_body(const char *body, uint64_t program_id,
                                 dm_nextendo_live_status *out) {
    if (out) memset(out, 0, sizeof *out);
    if (!body || !*body || !program_id) return 0;
    @autoreleasepool {
        NSData *data = [@(body) dataUsingEncoding:NSUTF8StringEncoding];
        id root = data.length ?
            [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        if (![root isKindOfClass:NSDictionary.class]) return 0;
        NSDictionary *game = live_entry_for_title(root, program_id);
        if (!game) return 1;
        debug_live_keys(game);
        NSArray *lobbies = [game[@"lobbies"] isKindOfClass:NSArray.class]
            ? game[@"lobbies"] : @[];
        NSMutableArray<NSString *> *details = [NSMutableArray array];
        for (id lobby in lobbies) {
            if (![lobby isKindOfClass:NSDictionary.class]) continue;
            NSString *detail = live_lobby_detail(lobby);
            if (detail.length) [details addObject:detail];
        }
        if (out) {
            out->lobby_count = (unsigned)lobbies.count;
            NSArray *players = [game[@"players"] isKindOfClass:NSArray.class]
                ? game[@"players"] : @[];
            out->player_count = (unsigned)players.count;
            NSString *summary = [details componentsJoinedByString:@" · "];
            snprintf(out->categories, sizeof out->categories, "%s",
                     summary.UTF8String ?: "");
        }
        return 1;
    }
}

static NSMutableDictionary<NSString *, NSDictionary *> *g_live_token_cache;
static dispatch_once_t g_live_token_once;

static int live_debug_enabled(void) {
    const char *enabled = getenv("DM_NEXTENDO_LIVE_DEBUG");
    return enabled && !strcmp(enabled, "1");
}

static NSString *live_access_token(NSString *origin, NSString *client,
                                   NSString *title, NSString **message) {
    dispatch_once(&g_live_token_once, ^{
        g_live_token_cache = [NSMutableDictionary dictionary];
    });
    NSString *key = [NSString stringWithFormat:@"%@\n%@\n%@", origin, client, title];
    @synchronized(g_live_token_cache) {
        NSDictionary *cached = g_live_token_cache[key];
        NSString *token = cached[@"token"];
        NSTimeInterval expires = [cached[@"expires"] doubleValue];
        if ([token isKindOfClass:NSString.class] && token.length &&
            expires > (NSTimeInterval)time(NULL) + 60)
            return token;
    }
    NSDictionary *tokens = refresh_tokens(origin, client, title, message);
    NSString *token = [tokens[@"access"] isKindOfClass:NSString.class]
        ? tokens[@"access"] : nil;
    if (!token.length) {
        if (live_debug_enabled())
            fprintf(stderr, "[nextendo] live token unavailable: %s\n",
                    message && *message && (*message).length ?
                        (*message).UTF8String : "no detail");
        return nil;
    }
    int expires_in = [tokens[@"raw"][@"expires_in"] intValue];
    if (expires_in <= 0) expires_in = 3600;
    @synchronized(g_live_token_cache) {
        g_live_token_cache[key] = @{
            @"token": token,
            @"expires": @((NSTimeInterval)time(NULL) + expires_in),
        };
    }
    return token;
}

static void clear_live_access_token(NSString *origin, NSString *client,
                                    NSString *title) {
    NSString *key = [NSString stringWithFormat:@"%@\n%@\n%@", origin, client, title];
    @synchronized(g_live_token_cache) {
        [g_live_token_cache removeObjectForKey:key];
    }
}

int dm_nextendo_live_status_json(const char *api_base, const char *client_id,
                                 const char *title_id, uint64_t program_id,
                                 dm_nextendo_live_status *out) {
    if (out) memset(out, 0, sizeof *out);
    if (!api_base || !*api_base || !client_id || !*client_id ||
        !title_id || !*title_id || !program_id)
        return 0;
    @autoreleasepool {
        NSString *origin = trim_slash(@(api_base));
        if (!valid_origin(origin)) return 0;
        NSString *client = @(client_id);
        NSString *title = @(title_id);
        for (int attempt = 0; attempt < 2; attempt++) {
            NSString *message = nil;
            NSString *token = live_access_token(origin, client, title, &message);
            if (!token.length) return 0;
            long status = 0;
            NSDictionary *json = http_json(
                [origin stringByAppendingString:@"/api/status/live"],
                @"GET", token, client, nil, nil, &status, &message, 5);
            if (!json && status == 401 && !attempt) {
                clear_live_access_token(origin, client, title);
                continue;
            }
            if (!json) {
                if (live_debug_enabled())
                    fprintf(stderr,
                            "[nextendo] live status HTTP %ld: %s\n",
                            status,
                            message && message.length ?
                                message.UTF8String : "no detail");
                return 0;
            }
            NSData *data = [NSJSONSerialization dataWithJSONObject:json
                                                           options:0 error:nil];
            char *body = data.length ? malloc(data.length + 1) : NULL;
            if (!body) return 0;
            memcpy(body, data.bytes, data.length);
            body[data.length] = 0;
            int result = dm_nextendo_live_status_body(body, program_id, out);
            free(body);
            return result;
        }
        return 0;
    }
}

static NSMutableDictionary *keychain_query(NSString *title_id) {
    return [@{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: kService,
        (__bridge id)kSecAttrAccount: title_id ?: @"",
    } mutableCopy];
}

static NSString *keychain_load(NSString *title_id) {
    NSMutableDictionary *query = keychain_query(title_id);
    [query addEntriesFromDictionary:@{
        (__bridge id)kSecReturnData: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitOne,
    }];
    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    if (status != errSecSuccess || !result) return nil;
    NSData *data = CFBridgingRelease(result);
    return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
}

static BOOL keychain_store(NSString *title_id, NSString *token) {
    if (!token.length) return NO;
    NSData *data = [token dataUsingEncoding:NSUTF8StringEncoding];
    SecItemDelete((__bridge CFDictionaryRef)keychain_query(title_id));
    NSMutableDictionary *item = keychain_query(title_id);
    [item addEntriesFromDictionary:@{
        (__bridge id)kSecValueData: data,
        (__bridge id)kSecAttrAccessible: (__bridge id)kSecAttrAccessibleAfterFirstUnlock,
    }];
    return SecItemAdd((__bridge CFDictionaryRef)item, NULL) == errSecSuccess;
}

static void keychain_delete(NSString *title_id) {
    SecItemDelete((__bridge CFDictionaryRef)keychain_query(title_id));
}

static NSString *nextendo_message(NSString *fallback, long status) {
    if (status == 401 || status == 403) return @"Nextendo 登录已失效，请重新登录";
    if (status == 429) return @"Nextendo 请求过于频繁，请稍后再试";
    if (status >= 500) return @"Nextendo 服务暂时不可用";
    return fallback.length ? fallback : @"Nextendo 请求失败";
}

static NSDictionary *refresh_tokens(NSString *origin, NSString *client_id,
                                    NSString *title_id, NSString **message) {
    NSString *refresh = keychain_load(title_id);
    if (!refresh.length) {
        if (message) *message = @"尚未登录 Nextendo";
        return nil;
    }
    long status = 0;
    NSString *detail = nil;
    NSString *body = form(@[
        @[@"grant_type", @"refresh_token"],
        @[@"refresh_token", refresh],
        @[@"client_id", client_id],
    ]);
    NSDictionary *tokens = json_post(origin, @"/api/oauth/token", body, client_id,
                                     &status, &detail);
    if (!tokens) {
        if (status == 401 || status == 403) keychain_delete(title_id);
        if (message) *message = nextendo_message(detail, status);
        return nil;
    }
    NSString *new_refresh = [tokens[@"refresh_token"] isKindOfClass:NSString.class]
        ? tokens[@"refresh_token"] : refresh;
    if (!new_refresh.length || !keychain_store(title_id, new_refresh)) {
        if (message) *message = @"无法保存 Nextendo 登录";
        return nil;
    }
    NSString *access = [tokens[@"access_token"] isKindOfClass:NSString.class]
        ? tokens[@"access_token"] : nil;
    if (!access.length) {
        if (message) *message = @"Nextendo 没有返回访问令牌";
        return nil;
    }
    return @{@"access": access, @"refresh": new_refresh, @"raw": tokens};
}

static NSDictionary *account_profile(NSString *origin, NSString *client_id, NSString *access,
                                     NSString **message) {
    long status = 0;
    NSString *detail = nil;
    NSDictionary *profile = json_get(origin, @"/api/oauth/userinfo", access, client_id,
                                     &status, &detail);
    if (!profile) {
        if (message) *message = nextendo_message(detail, status);
        return nil;
    }
    NSString *username = [profile[@"username"] isKindOfClass:NSString.class]
        ? profile[@"username"] : @"";
    NSString *display = [profile[@"display_name"] isKindOfClass:NSString.class]
        ? profile[@"display_name"] : username;
    NSString *friend_code = [profile[@"friend_code"] isKindOfClass:NSString.class]
        ? profile[@"friend_code"] : @"";
    id pid = profile[@"pid"] ?: @0;
    NSString *account = profile[@"npln_account_id"] ?: profile[@"account_hex"] ?: @"";
    detail = nil;
    status = 0;
    NSDictionary *me = json_get(origin, @"/api/me", access, client_id,
                                &status, &detail);
    const char *account_debug = getenv("DM_NEXTENDO_ACCOUNT_DEBUG");
    if (account_debug && !strcmp(account_debug, "1")) {
        NSArray *profile_keys = [profile.allKeys
            sortedArrayUsingSelector:@selector(compare:)];
        NSArray *me_keys = [me.allKeys sortedArrayUsingSelector:@selector(compare:)];
        NSArray *nested_keys = [me[@"account"] isKindOfClass:NSDictionary.class]
            ? [((NSDictionary *)me[@"account"]).allKeys
                sortedArrayUsingSelector:@selector(compare:)] : @[];
        fprintf(stderr,
                "[nextendo] identity keys=%s /api/me keys=%s account keys=%s\n",
                [[profile_keys componentsJoinedByString:@","] UTF8String],
                [[me_keys componentsJoinedByString:@","] UTF8String],
                [[nested_keys componentsJoinedByString:@","] UTF8String]);
    }
    for (NSDictionary *object in @[
             me ?: @{},
             [me[@"account"] isKindOfClass:NSDictionary.class]
                 ? me[@"account"] : @{}]) {
        if (![object isKindOfClass:NSDictionary.class]) continue;
        if (!username.length && [object[@"username"] isKindOfClass:NSString.class])
            username = object[@"username"];
        if (!friend_code.length &&
            [object[@"friend_code"] isKindOfClass:NSString.class])
            friend_code = object[@"friend_code"];
        if ((!pid || [pid isEqual:@0]) && object[@"pid"]) pid = object[@"pid"];
        for (NSString *key in @[@"npln_account_id", @"account_hex"]) {
            if (account.length) break;
            id candidate = object[key];
            if (![candidate isKindOfClass:NSString.class]) continue;
            NSString *text = candidate;
            NSCharacterSet *not_hex = [[NSCharacterSet
                characterSetWithCharactersInString:@"0123456789abcdefABCDEF"] invertedSet];
            if (text.length == 16 &&
                [text rangeOfCharacterFromSet:not_hex].location == NSNotFound)
                account = text;
        }
    }
    if (!username.length) {
        if (message) *message = @"Nextendo 账户资料不完整";
        return nil;
    }
    return @{
        @"state": @"linked",
        @"active": @YES,
        @"username": username,
        @"display_name": display.length ? display : username,
        @"friend_code": friend_code,
        @"pid": pid,
        @"account": account,
        @"message": @"Nextendo 已登录",
    };
}

static int make_listener(uint16_t *port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    struct sockaddr_in address = {
        .sin_len = sizeof address,
        .sin_family = AF_INET,
        .sin_port = 0,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
    };
    if (bind(fd, (struct sockaddr *)&address, sizeof address) ||
        listen(fd, 1)) {
        close(fd);
        return -1;
    }
    socklen_t length = sizeof address;
    if (getsockname(fd, (struct sockaddr *)&address, &length)) {
        close(fd);
        return -1;
    }
    *port = ntohs(address.sin_port);
    return fd;
}

static NSString *wait_callback(int listener, const char *expected_state,
                               int timeout_seconds) {
    struct pollfd pfd = {.fd = listener, .events = POLLIN};
    if (poll(&pfd, 1, timeout_seconds * 1000) <= 0) return nil;
    int client = accept(listener, NULL, NULL);
    if (client < 0) return nil;
    char request[16384] = {0};
    ssize_t count = recv(client, request, sizeof request - 1, 0);
    NSString *reply = @"<html><meta charset=\"utf-8\"><body style=\"font-family:-apple-system;padding:32px\">"
                       "<h2>登录已完成</h2><p>可以回到游戏。</p></body></html>";
    NSData *html = [reply dataUsingEncoding:NSUTF8StringEncoding];
    NSString *headers = [NSString stringWithFormat:
        @"HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
         "Content-Length: %lu\r\nConnection: close\r\n\r\n",
        (unsigned long)html.length];
    NSMutableData *response = [[headers dataUsingEncoding:NSUTF8StringEncoding] mutableCopy];
    [response appendData:html];
    (void)send(client, response.bytes, response.length, 0);
    close(client);
    if (count <= 0) return nil;
    NSString *line = [[NSString alloc] initWithBytes:request length:(NSUInteger)count
                                            encoding:NSUTF8StringEncoding];
    if (!line.length) return nil;
    NSRange end = [line rangeOfString:@"\r\n"];
    if (end.location == NSNotFound) end = [line rangeOfString:@"\n"];
    NSString *request_line = end.location == NSNotFound ? line :
        [line substringToIndex:end.location];
    NSArray<NSString *> *parts = [request_line componentsSeparatedByString:@" "];
    if (parts.count < 2 || ![parts[0] isEqual:@"GET"]) return nil;
    NSString *target = parts[1];
    if (![target hasPrefix:kCallbackPath]) return nil;
    NSDictionary<NSString *, NSString *> *values = callback_values(target);
    NSString *state = values[@"state"] ?: @"";
    NSString *wanted = expected_state ? [NSString stringWithUTF8String:expected_state] : @"";
    if (![state isEqual:wanted]) return nil;
    if ((values[@"error"] ?: @"").length) return [@"error:" stringByAppendingString:values[@"error"]];
    NSString *code = values[@"code"] ?: @"";
    return code.length ? code : nil;
}

static NSDictionary *login(NSString *origin, NSString *client_id, NSString *title_id,
                           NSString **message) {
    NSString *verifier = random_text(32);
    NSString *challenge = pkce_challenge(verifier);
    NSString *state = random_text(24);
    uint16_t port = 0;
    int listener = make_listener(&port);
    if (listener < 0) {
        *message = @"无法打开 Nextendo 登录回调端口";
        return nil;
    }
    NSString *redirect = [NSString stringWithFormat:@"http://127.0.0.1:%u%@", port, kCallbackPath];
    NSString *query = form(@[
        @[@"response_type", @"code"],
        @[@"client_id", client_id],
        @[@"redirect_uri", redirect],
        @[@"code_challenge", challenge],
        @[@"code_challenge_method", @"S256"],
        @[@"scope", kScopes],
        @[@"state", state],
    ]);
    NSString *authorize = [NSString stringWithFormat:@"%@/api/oauth/authorize?%@", origin, query];
    NSURL *url = [NSURL URLWithString:authorize];
    if (!url || ![[NSWorkspace sharedWorkspace] openURL:url]) {
        close(listener);
        *message = @"无法打开 Nextendo 登录页面";
        return nil;
    }
    NSString *code = wait_callback(listener, state.UTF8String, kLoginTimeoutSeconds);
    close(listener);
    if (!code.length) {
        *message = @"Nextendo 登录超时或已取消";
        return nil;
    }
    if ([code hasPrefix:@"error:"]) {
        *message = @"Nextendo 登录被拒绝";
        return nil;
    }
    long status = 0;
    NSString *detail = nil;
    NSString *body = form(@[
        @[@"grant_type", @"authorization_code"],
        @[@"code", code],
        @[@"redirect_uri", redirect],
        @[@"client_id", client_id],
        @[@"code_verifier", verifier],
    ]);
    NSDictionary *tokens = json_post(origin, @"/api/oauth/token", body, client_id,
                                     &status, &detail);
    if (!tokens) {
        *message = nextendo_message(detail, status);
        return nil;
    }
    NSString *refresh = [tokens[@"refresh_token"] isKindOfClass:NSString.class]
        ? tokens[@"refresh_token"] : nil;
    NSString *access = [tokens[@"access_token"] isKindOfClass:NSString.class]
        ? tokens[@"access_token"] : nil;
    if (!refresh.length || !access.length || !keychain_store(title_id, refresh)) {
        *message = @"无法保存 Nextendo 登录";
        return nil;
    }
    return account_profile(origin, client_id, access, message);
}

static BOOL write_ca(NSString *pem, NSString *output_dir, NSString **path,
                     NSString **message) {
    if (!pem.length || !output_dir.length) {
        *message = @"Nextendo 网络证书缺失";
        return NO;
    }
    NSError *error = nil;
    if (![[NSFileManager defaultManager] createDirectoryAtPath:output_dir
            withIntermediateDirectories:YES attributes:nil error:&error]) {
        *message = error.localizedDescription ?: @"无法创建 Nextendo 配置目录";
        return NO;
    }
    NSString *file = [output_dir stringByAppendingPathComponent:@"nextendo-ca.pem"];
    if (![pem writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:&error]) {
        *message = error.localizedDescription ?: @"无法保存 Nextendo 网络证书";
        return NO;
    }
    chmod(file.fileSystemRepresentation, 0600);
    *path = file;
    return YES;
}

int dm_nextendo_auth_login_json(const char *api_base, const char *client_id,
                                const char *title_id, char *out, size_t capacity) {
    @autoreleasepool {
        NSString *origin = trim_slash(api_base ? @(api_base) : @"https://nextendo.network");
        NSString *client = client_id ? @(client_id) : @"";
        NSString *title = title_id ? @(title_id) : @"";
        if (!valid_origin(origin)) return write_error("Nextendo 服务地址无效", out, capacity);
        if (![client hasPrefix:@"nxc_"] || !title.length)
            return write_error("Nextendo 客户端尚未配置", out, capacity);
        NSString *message = nil;
        NSDictionary *profile = login(origin, client, title, &message);
        if (!profile) return write_error(message.UTF8String, out, capacity);
        return write_json(profile, out, capacity);
    }
}

int dm_nextendo_auth_status_json(const char *api_base, const char *client_id,
                                 const char *title_id, char *out, size_t capacity) {
    @autoreleasepool {
        NSString *origin = trim_slash(api_base ? @(api_base) : @"https://nextendo.network");
        NSString *client = client_id ? @(client_id) : @"";
        NSString *title = title_id ? @(title_id) : @"";
        if (!valid_origin(origin) || !client.length || !title.length)
            return write_error("Nextendo 客户端尚未配置", out, capacity);
        if (!keychain_load(title)) return write_json(@{
            @"state": @"unlinked", @"active": @NO, @"message": @"尚未登录 Nextendo",
        }, out, capacity);
        NSString *message = nil;
        NSDictionary *tokens = refresh_tokens(origin, client, title, &message);
        if (!tokens) return write_error(message.UTF8String, out, capacity);
        NSDictionary *profile = account_profile(origin, client, tokens[@"access"], &message);
        if (!profile) return write_error(message.UTF8String, out, capacity);
        return write_json(profile, out, capacity);
    }
}

int dm_nextendo_auth_prepare_json(const char *api_base, const char *client_id,
                                  const char *title_id, const char *output_dir,
                                  char *out, size_t capacity) {
    @autoreleasepool {
        NSString *origin = trim_slash(api_base ? @(api_base) : @"https://nextendo.network");
        NSString *client = client_id ? @(client_id) : @"";
        NSString *title = title_id ? @(title_id) : @"";
        NSString *folder = output_dir ? @(output_dir) : @"";
        if (!valid_origin(origin) || !client.length || !title.length || !folder.length)
            return write_error("Nextendo 会话配置不完整", out, capacity);
        NSString *message = nil;
        NSDictionary *tokens = refresh_tokens(origin, client, title, &message);
        if (!tokens) return write_error(message.UTF8String, out, capacity);
        NSString *access = tokens[@"access"];
        NSDictionary *profile = account_profile(origin, client, access, &message);
        if (!profile) return write_error(message.UTF8String, out, capacity);

        long status = 0;
        NSString *detail = nil;
        NSDictionary *game = http_json([origin stringByAppendingString:@"/api/nex-token"],
            @"POST", access, client, @"application/json",
            [@"{}" dataUsingEncoding:NSUTF8StringEncoding],
            &status, &detail, 20);
        if (!game) return write_error(nextendo_message(detail, status).UTF8String,
                                      out, capacity);
        NSString *nex = [game[@"nex_token"] isKindOfClass:NSString.class]
            ? game[@"nex_token"] : @"";
        if (![nex hasPrefix:@"nx2"]) return write_error("Nextendo 没有返回游戏令牌",
                                                        out, capacity);
        NSDictionary *network = json_get(origin, @"/api/developers/network-config",
                                         access, client, &status, &detail);
        if (!network) return write_error(nextendo_message(detail, status).UTF8String,
                                         out, capacity);
        NSString *server = [network[@"server_host"] isKindOfClass:NSString.class]
            ? network[@"server_host"] : @"";
        NSString *nat = [network[@"nat_host"] isKindOfClass:NSString.class]
            ? network[@"nat_host"] : @"";
        NSString *server_ip = resolved_ipv4(server);
        NSString *nat_ip = resolved_ipv4(nat);
        if (!server_ip.length) server_ip = server;
        if (!nat_ip.length) nat_ip = nat;
        NSString *pem = [network[@"ca_pem"] isKindOfClass:NSString.class]
            ? network[@"ca_pem"] : @"";
        if (!server.length || !nat.length || !pem.length)
            return write_error("Nextendo 网络配置不完整", out, capacity);
        NSString *ca_path = nil;
        if (!write_ca(pem, folder, &ca_path, &message))
            return write_error(message.UTF8String, out, capacity);

        NSDictionary *online = json_get(origin, @"/api/online-status", nex, client,
                                        &status, &detail);
        if (!online) return write_error(nextendo_message(detail, status).UTF8String,
                                        out, capacity);
        if (![online[@"allow"] boolValue]) {
            NSString *reason = [online[@"reason"] isKindOfClass:NSString.class]
                ? online[@"reason"] : @"unknown";
            NSString *text = @"当前 Nextendo 账户暂时不能联机";
            if ([reason isEqual:@"suspended"]) text = @"当前 Nextendo 账户已被暂停";
            else if ([reason isEqual:@"unverified"]) text = @"请先验证 Nextendo 账户邮箱";
            else if ([reason isEqual:@"discord_unlinked"]) text = @"请先绑定 Nextendo Discord";
            else if ([reason isEqual:@"elsewhere"]) text = @"该 Nextendo 账户正在其他设备联机";
            return write_json(@{
                @"state": @"refused", @"active": @NO, @"reason": reason,
                @"message": text,
            }, out, capacity);
        }
        int expires = [game[@"expires_in"] intValue];
        if (expires <= 0) expires = 24 * 60 * 60;
        long long expires_at = (long long)time(NULL) + expires;
        NSMutableDictionary *session = [@{
            @"state": @"ready",
            @"active": @YES,
            @"username": profile[@"username"] ?: @"",
            @"friend_code": profile[@"friend_code"] ?: @"",
            @"pid": profile[@"pid"] ?: @0,
            @"account": profile[@"account"] ?: @"",
            @"nex_token": nex,
            @"server_host": server,
            @"nat_host": nat,
            @"server_ip": server_ip,
            @"nat_ip": nat_ip,
            @"ca_file": ca_path,
            @"expires_at": @(expires_at),
            @"message": @"Nextendo 会话已准备",
        } mutableCopy];
        return write_json(session, out, capacity);
    }
}

int dm_nextendo_auth_logout_json(const char *api_base, const char *client_id,
                                 const char *title_id, char *out, size_t capacity) {
    @autoreleasepool {
        NSString *origin = trim_slash(api_base ? @(api_base) : @"https://nextendo.network");
        NSString *client = client_id ? @(client_id) : @"";
        NSString *title = title_id ? @(title_id) : @"";
        if (!valid_origin(origin) || !client.length || !title.length)
            return write_error("Nextendo 客户端尚未配置", out, capacity);
        NSString *refresh = keychain_load(title);
        keychain_delete(title);
        if (refresh.length) {
            NSString *body = form(@[ @[@"token", refresh] ]);
            (void)json_post(origin, @"/api/oauth/revoke", body, client, NULL, NULL);
        }
        return write_json(@{
            @"state": @"unlinked", @"active": @NO, @"message": @"已退出 Nextendo",
        }, out, capacity);
    }
}
