#import <Foundation/Foundation.h>
#import <Security/Security.h>
#import <CommonCrypto/CommonDigest.h>

#include "dm_lan_auth.h"

#include <limits.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/*
 * The Worker's public session-signing key. This is public verification data;
 * the corresponding private JWK exists only as a Cloudflare Worker Secret.
 */
static NSString *const kSigningX = @"kjL8jUnF0aTjlsnUnZ-RGVs6WfGGSOPszUHtGvUO2ow";
static NSString *const kSigningY = @"DLDoUaBQUvkSRH4R1Bp4UNA-CFDMPk4UtW4eCZfB27k";
static NSString *const kDeviceTag = @"org.nxnative.lan-device.v2";
static NSString *const kDefaultAPI = @"https://auth.gamex.de5.net";
static NSString *const kDefaultBuildFamily = @"no-lag-kart-1.8.0-lan";
static const long kHeartbeatIntervalSeconds = 30 * 60;
static const long kSessionExpiryMarginSeconds = 30;

enum {
    DM_LAN_AUTH_UNKNOWN = 0,
    DM_LAN_AUTH_PENDING = 1,
    DM_LAN_AUTH_ACTIVE = 2,
    DM_LAN_AUTH_REJECTED = 3,
    DM_LAN_AUTH_REVOKED = 4,
    DM_LAN_AUTH_ABSENT = 5,
    DM_LAN_AUTH_ERROR = 6,
};

static pthread_mutex_t g_session_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_device_key_lock = PTHREAD_MUTEX_INITIALIZER;
static SecKeyRef g_device_key;
static char g_session_token[4096];
static char g_session_id[128];
static char g_session_game_id[64];
static char g_session_build_family[160];
static char g_session_api[512];
static long long g_session_expires;
static _Atomic int g_session_capabilities;
static _Atomic int g_session_active;
static _Atomic int g_heartbeat_started;

static long long unix_now(void) {
    return (long long)time(NULL);
}

static NSString *b64url(NSData *data) {
    NSString *value = [data base64EncodedStringWithOptions:0];
    value = [value stringByReplacingOccurrencesOfString:@"+" withString:@"-"];
    value = [value stringByReplacingOccurrencesOfString:@"/" withString:@"_"];
    return [value stringByTrimmingCharactersInSet:
        [NSCharacterSet characterSetWithCharactersInString:@"="]];
}

static NSData *unb64url(NSString *value) {
    if (![value isKindOfClass:NSString.class] || !value.length) return nil;
    NSString *s = [[value stringByReplacingOccurrencesOfString:@"-" withString:@"+"]
        stringByReplacingOccurrencesOfString:@"_" withString:@"/"];
    while (s.length % 4) s = [s stringByAppendingString:@"="];
    return [[NSData alloc] initWithBase64EncodedString:s options:0];
}

static NSData *sha256(NSData *data) {
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data.bytes, (CC_LONG)data.length, digest);
    return [NSData dataWithBytes:digest length:sizeof digest];
}

static NSString *hex_string(NSData *data) {
    const unsigned char *bytes = data.bytes;
    NSMutableString *s = [NSMutableString stringWithCapacity:data.length * 2];
    for (NSUInteger i = 0; i < data.length; i++) [s appendFormat:@"%02x", bytes[i]];
    return s;
}

static NSString *json_quote(NSString *value) {
    NSData *data = [NSJSONSerialization dataWithJSONObject:@[value ?: @""]
        options:0 error:nil];
    NSString *array = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if (array.length < 2) return @"\"\"";
    return [array substringWithRange:NSMakeRange(1, array.length - 2)];
}

static NSString *random_nonce(void) {
    unsigned char bytes[24];
    if (SecRandomCopyBytes(kSecRandomDefault, sizeof bytes, bytes) != errSecSuccess) {
        arc4random_buf(bytes, sizeof bytes);
    }
    return b64url([NSData dataWithBytes:bytes length:sizeof bytes]);
}

static NSString *lan_release_id(void) {
    const char *value = getenv("S2M_RELEASE_ID");
    if (value && *value) return @(value);
    char executable[PATH_MAX];
    uint32_t size = sizeof executable;
    if (_NSGetExecutablePath(executable, &size)) return @"";
    NSString *path = @(executable);
    NSString *info = [[[path stringByDeletingLastPathComponent]
        stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"Info.plist"];
    NSDictionary *plist = [NSDictionary dictionaryWithContentsOfFile:info];
    NSString *release = plist[@"DMReleaseID"];
    return [release isKindOfClass:NSString.class] ? release : @"";
}

static BOOL digest_has_leading_zero_bits(const unsigned char *digest, int difficulty) {
    int remaining = difficulty;
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; i++) {
        if (remaining <= 0) return YES;
        unsigned char byte = digest[i];
        if (!byte) {
            remaining -= 8;
            continue;
        }
        int zeros = __builtin_clz((unsigned int)byte) - 24;
        return remaining <= zeros;
    }
    return remaining <= 0;
}

static NSString *solve_registration_challenge(NSString *nonce, NSString *hash,
                                               NSNumber *difficulty,
                                               NSString **message) {
    if (![nonce isKindOfClass:NSString.class] || !nonce.length ||
        ![hash isKindOfClass:NSString.class] || !hash.length ||
        ![difficulty isKindOfClass:NSNumber.class]) {
        if (message) *message = @"设备注册挑战无效";
        return nil;
    }
    NSString *prefix = [NSString stringWithFormat:@"%@:%@:", nonce, hash];
    const char *prefix_utf8 = prefix.UTF8String;
    size_t prefix_length = strlen(prefix_utf8);
    char input[512];
    if (prefix_length + 24 >= sizeof input) {
        if (message) *message = @"设备注册挑战过长";
        return nil;
    }
    memcpy(input, prefix_utf8, prefix_length);
    int bits = difficulty.intValue;
    if (bits < 1 || bits > 24) {
        if (message) *message = @"设备注册挑战难度无效";
        return nil;
    }
    for (uint64_t solution = 0; solution < 50000000ULL; solution++) {
        int length = snprintf(input + prefix_length, sizeof input - prefix_length,
                              "%llu", (unsigned long long)solution);
        if (length <= 0 || prefix_length + (size_t)length >= sizeof input) break;
        unsigned char digest[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(input, (CC_LONG)(prefix_length + (size_t)length), digest);
        if (digest_has_leading_zero_bits(digest, bits)) {
            return [NSString stringWithFormat:@"%llu", (unsigned long long)solution];
        }
    }
    if (message) *message = @"设备注册校验耗时过长，请重试";
    return nil;
}

static NSData *tag_data(void) {
    return [kDeviceTag dataUsingEncoding:NSUTF8StringEncoding];
}

static SecKeyRef copy_device_key(void) {
    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassKey,
        (__bridge id)kSecAttrKeyType: (__bridge id)kSecAttrKeyTypeECSECPrimeRandom,
        (__bridge id)kSecAttrApplicationTag: tag_data(),
        (__bridge id)kSecReturnRef: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitOne,
    };
    SecKeyRef key = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query,
                                           (CFTypeRef *)&key);
    return status == errSecSuccess ? key : NULL;
}

static SecKeyRef create_device_key(void) {
    NSDictionary *private = @{
        (__bridge id)kSecAttrIsPermanent: @YES,
        (__bridge id)kSecAttrApplicationTag: tag_data(),
        (__bridge id)kSecAttrAccessible:
            (__bridge id)kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly,
        (__bridge id)kSecAttrSynchronizable: @NO,
    };
    NSDictionary *secure = @{
        (__bridge id)kSecAttrKeyType: (__bridge id)kSecAttrKeyTypeECSECPrimeRandom,
        (__bridge id)kSecAttrKeySizeInBits: @256,
        (__bridge id)kSecAttrTokenID: (__bridge id)kSecAttrTokenIDSecureEnclave,
        (__bridge id)kSecPrivateKeyAttrs: private,
    };
    SecKeyRef key = SecKeyCreateRandomKey((__bridge CFDictionaryRef)secure, NULL);
    if (key) return key;
    NSDictionary *software = @{
        (__bridge id)kSecAttrKeyType: (__bridge id)kSecAttrKeyTypeECSECPrimeRandom,
        (__bridge id)kSecAttrKeySizeInBits: @256,
        (__bridge id)kSecPrivateKeyAttrs: private,
    };
    return SecKeyCreateRandomKey((__bridge CFDictionaryRef)software, NULL);
}

static SecKeyRef ensure_device_key(void) {
    pthread_mutex_lock(&g_device_key_lock);
    if (!g_device_key) {
        g_device_key = copy_device_key();
        if (!g_device_key) g_device_key = create_device_key();
        if (!g_device_key) g_device_key = copy_device_key();
    }
    if (g_device_key) CFRetain(g_device_key);
    SecKeyRef key = g_device_key;
    pthread_mutex_unlock(&g_device_key_lock);
    return key;
}

typedef struct {
    SecKeyRef private_key;
    SecKeyRef public_key;
    NSString *x;
    NSString *y;
    NSString *jwk;
    NSString *hash;
    NSString *device_id;
} dm_device_identity;

static void identity_free(dm_device_identity *identity) {
    if (identity->private_key) CFRelease(identity->private_key);
    if (identity->public_key) CFRelease(identity->public_key);
    memset((void *)identity, 0, sizeof *identity);
}

static int identity_load(dm_device_identity *identity) {
    memset((void *)identity, 0, sizeof *identity);
    identity->private_key = ensure_device_key();
    if (!identity->private_key) return 0;
    identity->public_key = SecKeyCopyPublicKey(identity->private_key);
    if (!identity->public_key) {
        identity_free(identity);
        return 0;
    }
    CFErrorRef error = NULL;
    NSData *raw = CFBridgingRelease(SecKeyCopyExternalRepresentation(
        identity->public_key, &error));
    if (!raw || raw.length != 65 || ((const unsigned char *)raw.bytes)[0] != 4) {
        if (error) CFRelease(error);
        identity_free(identity);
        return 0;
    }
    identity->x = b64url([raw subdataWithRange:NSMakeRange(1, 32)]);
    identity->y = b64url([raw subdataWithRange:NSMakeRange(33, 32)]);
    identity->jwk = [NSString stringWithFormat:
        @"{\"kty\":\"EC\",\"crv\":\"P-256\",\"x\":%@,\"y\":%@}",
        json_quote(identity->x), json_quote(identity->y)];
    identity->hash = hex_string(sha256(
        [identity->jwk dataUsingEncoding:NSUTF8StringEncoding]));
    identity->device_id = [@"dev_" stringByAppendingString:identity->hash];
    return 1;
}

static size_t der_length(const unsigned char **cursor, const unsigned char *end) {
    if (*cursor >= end) return SIZE_MAX;
    unsigned char first = *(*cursor)++;
    if (!(first & 0x80)) return first;
    unsigned count = first & 0x7f;
    if (!count || count > sizeof(size_t) || (size_t)(end - *cursor) < count)
        return SIZE_MAX;
    size_t value = 0;
    while (count--) value = (value << 8) | *(*cursor)++;
    return value;
}

static NSData *der_signature(NSData *signature) {
    const unsigned char *start = signature.bytes;
    const unsigned char *end = start + signature.length;
    if (start >= end || *start++ != 0x30) return nil;
    if (der_length(&start, end) == SIZE_MAX) return nil;
    unsigned char raw[64] = {0};
    for (int part = 0; part < 2; part++) {
        if (start >= end || *start++ != 0x02) return nil;
        size_t length = der_length(&start, end);
        if (length == SIZE_MAX || (size_t)(end - start) < length) return nil;
        while (length > 1 && *start == 0) { start++; length--; }
        if (length > 32) return nil;
        memcpy(raw + part * 32 + (32 - length), start, length);
        start += length;
    }
    return [NSData dataWithBytes:raw length:sizeof raw];
}

static NSData *raw_signature(NSData *raw) {
    if (raw.length != 64) return nil;
    const unsigned char *p = raw.bytes;
    unsigned char output[72];
    size_t at = 2;
    for (int part = 0; part < 2; part++) {
        const unsigned char *v = p + part * 32;
        size_t length = 32;
        while (length > 1 && *v == 0) { v++; length--; }
        int pad = (v[0] & 0x80) != 0;
        output[at++] = 0x02;
        output[at++] = (unsigned char)(length + pad);
        if (pad) output[at++] = 0;
        memcpy(output + at, v, length);
        at += length;
    }
    output[0] = 0x30;
    output[1] = (unsigned char)(at - 2);
    return [NSData dataWithBytes:output length:at];
}

static NSData *device_signature(dm_device_identity *identity, NSString *canonical) {
    NSData *message = [canonical dataUsingEncoding:NSUTF8StringEncoding];
    CFErrorRef error = NULL;
    NSData *der = CFBridgingRelease(SecKeyCreateSignature(
        identity->private_key,
        kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
        (__bridge CFDataRef)message, &error));
    if (!der && error) CFRelease(error);
    return der_signature(der);
}

static BOOL post_json_retryable(NSError *error) {
    if (!error || ![error.domain isEqualToString:NSURLErrorDomain]) return NO;
    switch (error.code) {
        case NSURLErrorTimedOut:
        case NSURLErrorNetworkConnectionLost:
        case NSURLErrorCannotFindHost:
        case NSURLErrorCannotConnectToHost:
        case NSURLErrorDNSLookupFailed:
        case NSURLErrorSecureConnectionFailed:
            return YES;
        default:
            return NO;
    }
}

static NSDictionary *post_json(NSString *api, NSString *path, NSDictionary *body,
                               long *http_status, NSString **message) {
    NSURL *url = [NSURL URLWithString:[api stringByAppendingString:path]];
    if (!url) {
        if (message) *message = @"联机授权地址无效";
        return nil;
    }
    NSData *body_data = [NSJSONSerialization dataWithJSONObject:body options:0 error:nil];
    __block NSData *received = nil;
    __block NSHTTPURLResponse *response = nil;
    __block NSError *failure = nil;
    for (int attempt = 0; attempt < 3; attempt++) {
        NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
        request.HTTPMethod = @"POST";
        request.timeoutInterval = 45;
        [request setValue:@"application/json" forHTTPHeaderField:@"content-type"];
        request.HTTPBody = body_data;
        NSURLSessionConfiguration *configuration =
            [NSURLSessionConfiguration ephemeralSessionConfiguration];
        configuration.HTTPCookieStorage = nil;
        configuration.URLCache = nil;
        configuration.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
        NSURLSession *session = [NSURLSession sessionWithConfiguration:configuration];
        received = nil;
        response = nil;
        failure = nil;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        [[session dataTaskWithRequest:request completionHandler:
            ^(NSData *data, NSURLResponse *urlResponse, NSError *error) {
                received = data;
                response = (NSHTTPURLResponse *)urlResponse;
                failure = error;
                dispatch_semaphore_signal(done);
            }] resume];
        dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_SEC));
        [session invalidateAndCancel];
        if (!failure && !response) {
            failure = [NSError errorWithDomain:NSURLErrorDomain
                                          code:NSURLErrorTimedOut
                                      userInfo:@{NSLocalizedDescriptionKey: @"请求超时"}];
        }
        if (!failure || attempt == 2 || !post_json_retryable(failure)) break;
        usleep(1000000);
    }
    if (http_status) *http_status = response.statusCode;
    if (failure) {
        if (message) *message = [NSString stringWithFormat:@"无法连接授权服务：%@",
            failure.localizedDescription ?: @"网络错误"];
        return nil;
    }
    NSDictionary *value = received.length
        ? [NSJSONSerialization JSONObjectWithData:received options:0 error:nil] : nil;
    if (![value isKindOfClass:NSDictionary.class]) {
        if (message) *message = @"授权服务返回了无效响应";
        return nil;
    }
    if (response.statusCode < 200 || response.statusCode >= 300) {
        if (message) *message = value[@"error"] ?: @"授权服务拒绝了请求";
    }
    return value;
}

static NSDictionary *base_payload(NSString *op, NSString *device_id,
                                  NSString *timestamp, NSString *nonce) {
    return @{
        @"op": op,
        @"device_id": device_id,
        @"timestamp": @([timestamp longLongValue]),
        @"nonce": nonce,
    };
}

static NSString *register_canonical(dm_device_identity *identity,
                                    NSString *release_id,
                                    NSString *display_name,
                                    NSString *timestamp, NSString *nonce,
                                    NSString *challenge, NSString *solution) {
    return [NSString stringWithFormat:
        @"{\"op\":\"device.register.v1\",\"device_id\":%@,\"release_id\":%@,"
         "\"timestamp\":%@,\"nonce\":%@,\"display_name\":%@,"
         "\"public_key_hash\":%@,\"challenge\":%@,\"solution\":%@}",
        json_quote(identity->device_id), json_quote(release_id), timestamp,
        json_quote(nonce), json_quote(display_name), json_quote(identity->hash),
        json_quote(challenge), json_quote(solution)];
}

static int register_device(dm_device_identity *identity, NSString *api,
                           NSString *display_name, NSString **message,
                           long *http_status) {
    NSString *release = lan_release_id();
    if (!release.length) {
        if (message) *message = @"无法读取当前发布版本标识";
        return 0;
    }
    NSString *timestamp = [NSString stringWithFormat:@"%lld", unix_now()];
    NSString *nonce = random_nonce();
    NSString *canonical = register_canonical(identity, release, display_name,
                                             timestamp, nonce, @"", @"");
    NSData *signature = device_signature(identity, canonical);
    if (!signature) {
        if (message) *message = @"无法签署设备注册请求";
        return 0;
    }
    NSDictionary *public_jwk = @{
        @"kty": @"EC", @"crv": @"P-256", @"x": identity->x, @"y": identity->y,
    };
    NSDictionary *body = @{
        @"op": @"device.register.v1",
        @"device_id": identity->device_id,
        @"release_id": release,
        @"timestamp": @(timestamp.longLongValue),
        @"nonce": nonce,
        @"display_name": display_name,
        @"public_key_hash": identity->hash,
        @"challenge": @"",
        @"solution": @"",
        @"signature": b64url(signature),
        @"public_key_jwk": public_jwk,
    };
    NSDictionary *result = post_json(api, @"/v1/device/register", body,
                                     http_status, message);
    if ([result[@"error"] isEqual:@"registration challenge required"]) {
        if (message) *message = nil;
        NSDictionary *challenge = post_json(api, @"/v1/device/challenge", @{
            @"release_id": release,
            @"public_key_hash": identity->hash,
        }, http_status, message);
        if (!challenge || challenge[@"error"]) return 0;
        NSString *solution = solve_registration_challenge(challenge[@"nonce"],
            identity->hash, challenge[@"difficulty"], message);
        NSString *challenge_token = challenge[@"challenge"];
        if (!solution || ![challenge_token isKindOfClass:NSString.class] ||
            !challenge_token.length) return 0;

        timestamp = [NSString stringWithFormat:@"%lld", unix_now()];
        nonce = random_nonce();
        canonical = register_canonical(identity, release, display_name, timestamp,
                                       nonce, challenge_token, solution);
        signature = device_signature(identity, canonical);
        if (!signature) {
            if (message) *message = @"无法签署设备注册请求";
            return 0;
        }
        body = @{
            @"op": @"device.register.v1",
            @"device_id": identity->device_id,
            @"release_id": release,
            @"timestamp": @(timestamp.longLongValue),
            @"nonce": nonce,
            @"display_name": display_name,
            @"public_key_hash": identity->hash,
            @"challenge": challenge_token,
            @"solution": solution,
            @"signature": b64url(signature),
            @"public_key_jwk": public_jwk,
        };
        result = post_json(api, @"/v1/device/register", body, http_status, message);
    }
    if (result && !result[@"error"] && message) *message = nil;
    return result && !result[@"error"];
}

static NSString *signed_game_json(NSString *op, dm_device_identity *identity,
                                  NSString *game_id, NSString *build_family,
                                  int include_build) {
    NSString *release = lan_release_id();
    if (!release.length) return nil;
    NSString *timestamp = [NSString stringWithFormat:@"%lld", unix_now()];
    NSString *nonce = random_nonce();
    NSString *canonical = include_build
        ? [NSString stringWithFormat:
            @"{\"op\":%@,\"device_id\":%@,\"release_id\":%@,\"timestamp\":%@,"
             "\"nonce\":%@,\"game_id\":%@,\"build_family\":%@}",
            json_quote(op), json_quote(identity->device_id), json_quote(release),
            timestamp, json_quote(nonce), json_quote(game_id),
            json_quote(build_family)]
        : [NSString stringWithFormat:
            @"{\"op\":%@,\"device_id\":%@,\"release_id\":%@,\"timestamp\":%@,"
             "\"nonce\":%@,\"game_id\":%@}",
            json_quote(op), json_quote(identity->device_id), json_quote(release),
            timestamp, json_quote(nonce), json_quote(game_id)];
    NSData *signature = device_signature(identity, canonical);
    if (!signature) return nil;
    NSMutableDictionary *body = [@{
        @"op": op,
        @"device_id": identity->device_id,
        @"release_id": release,
        @"timestamp": @(timestamp.longLongValue),
        @"nonce": nonce,
        @"game_id": game_id,
        @"signature": b64url(signature),
    } mutableCopy];
    if (include_build) body[@"build_family"] = build_family;
    return [[NSString alloc] initWithData:
        [NSJSONSerialization dataWithJSONObject:body options:0 error:nil]
        encoding:NSUTF8StringEncoding];
}

static NSDictionary *post_signed_game(NSString *api, NSString *path,
                                      NSString *op, dm_device_identity *identity,
                                      NSString *game_id, NSString *build_family,
                                      int include_build, long *http_status,
                                      NSString **message) {
    NSData *body_data = [signed_game_json(op, identity, game_id, build_family,
                                          include_build)
        dataUsingEncoding:NSUTF8StringEncoding];
    NSDictionary *body = body_data ? [NSJSONSerialization JSONObjectWithData:body_data
        options:0 error:nil] : nil;
    if (![body isKindOfClass:NSDictionary.class]) {
        if (message) *message = @"无法签署游戏授权请求";
        return nil;
    }
    return post_json(api, path, body, http_status, message);
}

static int write_json(NSDictionary *value, char *out, size_t capacity) {
    if (!out || !capacity) return -1;
    NSData *data = [NSJSONSerialization dataWithJSONObject:value options:0 error:nil];
    NSString *text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if (!text) return -1;
    const char *utf8 = text.UTF8String;
    if (strlen(utf8) + 1 > capacity) return -1;
    strcpy(out, utf8);
    return 0;
}

static NSString *localized_auth_message(NSString *message) {
    if (!message.length) return @"联机授权失败";
    NSDictionary<NSString *, NSString *> *messages = @{
        @"capability not granted": @"当前联机模式没有获得授权",
        @"no active grant for this game": @"当前游戏没有有效授权",
        @"game has no enabled LAN authorization": @"当前游戏未启用联机授权",
        @"game has no enabled LAN authorization.": @"当前游戏未启用联机授权",
        @"build_family mismatch": @"游戏构建版本与授权不匹配",
        @"unknown device": @"设备尚未注册",
        @"device blocked": @"设备已被阻止",
        @"release blocked": @"当前游戏版本已被停止联机授权",
        @"release not registered": @"当前游戏版本尚未登记",
        @"invalid release_id": @"当前游戏版本标识无效",
        @"release mismatch": @"当前游戏版本与会话不匹配",
        @"invalid device signature": @"设备签名验证失败",
        @"registration challenge required": @"设备注册需要完成防滥用校验",
        @"invalid registration challenge": @"设备注册防滥用校验已失效",
        @"registration proof required": @"设备注册防滥用校验缺失",
        @"registration proof invalid": @"设备注册防滥用校验失败",
        @"public_key_hash mismatch": @"设备公钥标识不匹配",
        @"public_key_hash required": @"设备公钥标识缺失",
        @"signed request nonce already used": @"请求已重复，请重新尝试",
        @"session expired": @"联机会话已过期",
        @"game grant is not active": @"当前游戏的联机授权已失效",
        @"at least one capability required": @"至少需要授权一种联机能力",
        @"session_id and game_id required": @"联机会话请求不完整",
        @"game_id required": @"缺少游戏标识",
        @"game_id and build_family required": @"游戏标识或构建版本缺失",
        @"display_name required": @"设备名称不能为空",
        @"game request rate limit exceeded": @"授权申请过于频繁，请稍后再试",
        @"session rate limit exceeded": @"启动联机过于频繁，请稍后再试",
    };
    NSString *localized = messages[message];
    if (localized) return localized;
    if ([message rangeOfCharacterFromSet:
            [NSCharacterSet characterSetWithRange:NSMakeRange(0x4e00, 0x9fff)]].location
        != NSNotFound) return message;
    return @"联机授权失败，请稍后重试";
}

static NSDictionary *auth_result(long http_status, NSString *message,
                                 NSDictionary *body, NSString *fallback_device) {
    NSMutableDictionary *out = [@{
        @"state": @(DM_LAN_AUTH_ERROR),
        @"active": @NO,
        @"http_status": @(http_status),
        @"message": localized_auth_message(message),
        @"device_id": fallback_device ?: @"",
    } mutableCopy];
    NSString *status = [body[@"status"] isKindOfClass:NSString.class]
        ? body[@"status"] : @"";
    int state = DM_LAN_AUTH_ERROR;
    if ([status isEqual:@"pending"]) state = DM_LAN_AUTH_PENDING;
    else if ([status isEqual:@"active"]) state = DM_LAN_AUTH_ACTIVE;
    else if ([status isEqual:@"rejected"]) state = DM_LAN_AUTH_REJECTED;
    else if ([status isEqual:@"revoked"]) state = DM_LAN_AUTH_REVOKED;
    else if ([status isEqual:@"absent"]) state = DM_LAN_AUTH_ABSENT;
    out[@"state"] = @(state);
    out[@"active"] = @(state == DM_LAN_AUTH_ACTIVE);
    for (NSString *key in @[@"device_id", @"grant_id", @"game_id", @"game_name",
                            @"request_code", @"build_family"]) {
        if ([body[key] isKindOfClass:NSString.class]) out[key] = body[key];
    }
    if ([body[@"capabilities"] isKindOfClass:NSArray.class])
        out[@"capabilities"] = body[@"capabilities"];
    if (status.length) out[@"status"] = status;
    return out;
}

int dm_lan_auth_refresh_json(const char *api_base, const char *game_id,
                             const char *build_family, const char *display_name,
                             char *out, size_t capacity) {
    @autoreleasepool {
        dm_device_identity identity;
        if (!identity_load(&identity)) {
            return write_json(@{@"state": @(DM_LAN_AUTH_ERROR),
                @"active": @NO, @"message": @"无法创建或读取 Keychain 设备密钥"},
                out, capacity);
        }
        NSString *api = api_base && *api_base ? @(api_base) : kDefaultAPI;
        NSString *game = game_id && *game_id ? @(game_id) : @"";
        NSString *build = build_family && *build_family
            ? @(build_family) : kDefaultBuildFamily;
        NSString *name = display_name && *display_name
            ? @(display_name) : NSProcessInfo.processInfo.hostName;
        NSString *message = nil;
        long http_status = 0;
        int result;
        if (!register_device(&identity, api, name, &message, &http_status)) {
            result = write_json(auth_result(http_status, message, nil,
                                            identity.device_id),
                                out, capacity);
            identity_free(&identity);
            return result;
        }
        NSDictionary *status = post_signed_game(api, @"/v1/game/status",
            @"game.status.v1", &identity, game, build, 0, &http_status, &message);
        if (!status || status[@"error"]) {
            result = write_json(auth_result(http_status, message, status,
                                            identity.device_id),
                                out, capacity);
            identity_free(&identity);
            return result;
        }
        if ([status[@"status"] isEqual:@"absent"]) {
            status = post_signed_game(api, @"/v1/game/request",
                @"game.request.v1", &identity, game, build, 1,
                &http_status, &message);
        }
        if (!status) status = @{};
        NSString *detail = message;
        if (!detail) {
            NSString *state = status[@"status"] ?: @"";
            if ([state isEqual:@"pending"])
                detail = [NSString stringWithFormat:@"等待管理员批准，申请码 %@",
                          status[@"request_code"] ?: @"--"];
            else if ([state isEqual:@"active"]) detail = @"当前游戏已授权";
            else if ([state isEqual:@"rejected"]) detail = @"授权申请已被拒绝";
            else if ([state isEqual:@"revoked"]) detail = @"当前游戏的授权已撤销";
            else detail = @"当前游戏还没有授权";
        }
        result = write_json(auth_result(http_status, detail, status,
                                        identity.device_id),
                            out, capacity);
        identity_free(&identity);
        return result;
    }
}

static NSString *session_canonical(dm_device_identity *identity,
                                   NSString *game_id, NSString *build_family,
                                   NSString *capabilities,
                                   NSString *timestamp, NSString *nonce,
                                   NSString *release) {
    return [NSString stringWithFormat:
        @"{\"op\":\"session.start.v1\",\"device_id\":%@,\"release_id\":%@,"
         "\"timestamp\":%@,\"nonce\":%@,\"game_id\":%@,\"build_family\":%@,"
         "\"capabilities\":%@}",
        json_quote(identity->device_id), json_quote(release), timestamp,
        json_quote(nonce), json_quote(game_id), json_quote(build_family),
        capabilities];
}

int dm_lan_auth_start_json(const char *api_base, const char *game_id,
                           const char *build_family, char *out, size_t capacity) {
    @autoreleasepool {
        dm_device_identity identity;
        if (!identity_load(&identity)) {
            return write_json(@{@"state": @(DM_LAN_AUTH_ERROR),
                @"active": @NO, @"message": @"无法创建或读取 Keychain 设备密钥"},
                out, capacity);
        }
        NSString *api = api_base && *api_base ? @(api_base) : kDefaultAPI;
        NSString *game = game_id && *game_id ? @(game_id) : @"";
        NSString *build = build_family && *build_family
            ? @(build_family) : kDefaultBuildFamily;
        NSString *release = lan_release_id();
        if (!release.length) {
            int written = write_json(auth_result(0, @"无法读取当前发布版本标识",
                nil, identity.device_id), out, capacity);
            identity_free(&identity);
            return written;
        }
        NSString *message = nil;
        long http_status = 0;
        if (!register_device(&identity, api,
                NSProcessInfo.processInfo.hostName, &message, &http_status)) {
            int written = write_json(auth_result(http_status, message, nil,
                identity.device_id), out, capacity);
            identity_free(&identity);
            return written;
        }
        NSDictionary *status = post_signed_game(api, @"/v1/game/status",
            @"game.status.v1", &identity, game, build, 0, &http_status, &message);
        if (!status || ![status[@"status"] isEqual:@"active"]) {
            NSDictionary *view = auth_result(http_status,
                message ?: @"当前游戏没有有效授权", status, identity.device_id);
            int written = write_json(view, out, capacity);
            identity_free(&identity);
            return written;
        }
        NSArray *capabilities = status[@"capabilities"];
        if (![capabilities isKindOfClass:NSArray.class] || !capabilities.count) {
            int written = write_json(auth_result(http_status,
                @"当前游戏授权没有可用能力", status, identity.device_id),
                out, capacity);
            identity_free(&identity);
            return written;
        }
        NSData *capability_data = [NSJSONSerialization dataWithJSONObject:capabilities
            options:0 error:nil];
        NSString *capability_json = [[NSString alloc] initWithData:capability_data
            encoding:NSUTF8StringEncoding];
        NSString *timestamp = [NSString stringWithFormat:@"%lld", unix_now()];
        NSString *nonce = random_nonce();
        NSString *canonical = session_canonical(&identity, game, build,
                                                capability_json, timestamp, nonce,
                                                release);
        NSData *signature = device_signature(&identity, canonical);
        NSDictionary *body = signature ? @{
            @"op": @"session.start.v1",
            @"device_id": identity.device_id,
            @"release_id": release,
            @"timestamp": @(timestamp.longLongValue),
            @"nonce": nonce,
            @"game_id": game,
            @"build_family": build,
            @"capabilities": capabilities,
            @"signature": b64url(signature),
        } : nil;
        NSDictionary *result = body
            ? post_json(api, @"/v1/session/start", body, &http_status, &message)
            : nil;
        if (!message) {
            message = result[@"error"] ?: @"";
        }
        NSMutableDictionary *view = [auth_result(http_status, message, nil,
            identity.device_id) mutableCopy];
        NSString *token = [result[@"token"] isKindOfClass:NSString.class]
            ? result[@"token"] : @"";
        if (token.length) {
            char validation[DM_LAN_AUTH_JSON_SIZE];
            if (dm_lan_auth_validate_token(token.UTF8String, game.UTF8String,
                    build.UTF8String, identity.device_id.UTF8String,
                    validation, sizeof validation) == 0) {
                NSData *data = [@(validation) dataUsingEncoding:NSUTF8StringEncoding];
                NSDictionary *checked = [NSJSONSerialization JSONObjectWithData:data
                    options:0 error:nil];
                [view addEntriesFromDictionary:checked ?: @{}];
                view[@"active"] = @YES;
                view[@"state"] = @(DM_LAN_AUTH_ACTIVE);
                view[@"token"] = token;
                view[@"message"] = @"联机授权有效";
                for (NSString *key in @[@"session_id", @"game_id",
                                        @"expires_at"]) {
                    if (result[key]) view[key] = result[key];
                }
                if (result[@"capabilities"]) view[@"capabilities"] =
                    result[@"capabilities"];
            } else {
                view[@"state"] = @(DM_LAN_AUTH_ERROR);
                view[@"active"] = @NO;
                view[@"message"] = @"授权服务返回的 Session 签名无效";
            }
        }
        int written = write_json(view, out, capacity);
        identity_free(&identity);
        return written;
    }
}

static SecKeyRef signing_public_key(void) {
    NSData *x = unb64url(kSigningX);
    NSData *y = unb64url(kSigningY);
    if (x.length != 32 || y.length != 32) return NULL;
    unsigned char point[65];
    point[0] = 4;
    memcpy(point + 1, x.bytes, 32);
    memcpy(point + 33, y.bytes, 32);
    NSDictionary *attrs = @{
        (__bridge id)kSecAttrKeyType: (__bridge id)kSecAttrKeyTypeECSECPrimeRandom,
        (__bridge id)kSecAttrKeyClass: (__bridge id)kSecAttrKeyClassPublic,
        (__bridge id)kSecAttrKeySizeInBits: @256,
    };
    NSData *data = [NSData dataWithBytes:point length:sizeof point];
    SecKeyRef key = SecKeyCreateWithData((__bridge CFDataRef)data,
        (__bridge CFDictionaryRef)attrs, NULL);
    return key;
}

int dm_lan_auth_validate_token(const char *token, const char *game_id,
                               const char *build_family,
                               const char *expected_device_id,
                               char *out, size_t capacity) {
    @autoreleasepool {
        if (!token || !*token || !game_id || !*game_id) return -1;
        NSString *jwt = @(token);
        NSArray<NSString *> *parts = [jwt componentsSeparatedByString:@"."];
        if (parts.count != 3) {
            fprintf(stderr, "[lan-auth] token has %lu parts\n",
                    (unsigned long)parts.count);
            return -1;
        }
        NSData *signature = unb64url(parts[2]);
        NSData *der = signature.length == 64 ? raw_signature(signature) : signature;
        SecKeyRef key = signing_public_key();
        if (!der || !key) {
            fprintf(stderr, "[lan-auth] cannot decode session signature or signing key\n");
            if (key) CFRelease(key);
            return -1;
        }
        NSString *signed_text = [NSString stringWithFormat:@"%@.%@",
                                 parts[0], parts[1]];
        CFErrorRef verify_error = NULL;
        BOOL valid = SecKeyVerifySignature(key,
            kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
            (__bridge CFDataRef)[signed_text dataUsingEncoding:NSUTF8StringEncoding],
            (__bridge CFDataRef)der, &verify_error);
        CFRelease(key);
        if (!valid) {
            char reason[256] = "unknown";
            if (verify_error) {
                CFStringRef description = CFErrorCopyDescription(verify_error);
                if (description) {
                    CFStringGetCString(description, reason, sizeof reason,
                                       kCFStringEncodingUTF8);
                    CFRelease(description);
                }
            }
            fprintf(stderr, "[lan-auth] session signature verification failed: %s\n",
                    reason);
            if (verify_error) CFRelease(verify_error);
            return -1;
        }
        NSData *payload_data = unb64url(parts[1]);
        NSDictionary *payload = payload_data
            ? [NSJSONSerialization JSONObjectWithData:payload_data options:0 error:nil]
            : nil;
        if (![payload isKindOfClass:NSDictionary.class]) {
            fprintf(stderr, "[lan-auth] token payload is not an object\n");
            return -1;
        }
        if (![payload[@"typ"] isEqual:@"lan-session"]) {
            fprintf(stderr, "[lan-auth] token type is not lan-session\n");
            return -1;
        }
        if (![payload[@"game_id"] isEqual:@(game_id)]) {
            fprintf(stderr, "[lan-auth] token game mismatch: %s\n", game_id);
            return -1;
        }
        NSString *wanted_build = build_family && *build_family
            ? @(build_family) : kDefaultBuildFamily;
        if (![payload[@"build_family"] isEqual:wanted_build]) {
            fprintf(stderr, "[lan-auth] token build mismatch: %s\n",
                    wanted_build.UTF8String);
            return -1;
        }
        NSString *release = lan_release_id();
        if (!release.length || ![payload[@"release_id"] isEqual:release]) {
            fprintf(stderr, "[lan-auth] token release mismatch: %s\n",
                    release.length ? release.UTF8String : "(unreadable)");
            return -1;
        }
        long long expires = [payload[@"exp"] longLongValue];
        if (expires <= unix_now() + 15) {
            fprintf(stderr, "[lan-auth] token expired: %lld <= %lld\n",
                    expires, unix_now());
            return -1;
        }
        NSString *device = payload[@"sub"];
        if (expected_device_id && *expected_device_id &&
            ![device isEqual:@(expected_device_id)]) {
            fprintf(stderr, "[lan-auth] token device mismatch\n");
            return -1;
        }
        NSDictionary *result = @{
            @"state": @(DM_LAN_AUTH_ACTIVE),
            @"active": @YES,
            @"device_id": device ?: @"",
            @"grant_id": payload[@"grant_id"] ?: @"",
            @"session_id": payload[@"session_id"] ?: @"",
            @"game_id": payload[@"game_id"] ?: @"",
            @"game_name": payload[@"game_name"] ?: @"",
            @"build_family": payload[@"build_family"] ?: @"",
            @"release_id": payload[@"release_id"] ?: @"",
            @"capabilities": payload[@"capabilities"] ?: @[],
            @"expires_at": @(expires),
            @"message": @"联机授权有效",
        };
        int written = write_json(result, out, capacity);
        if (written) {
            fprintf(stderr, "[lan-auth] token result does not fit output (%zu)\n",
                    capacity);
        }
        return written;
    }
}

static NSDictionary *parse_validation(const char *text) {
    NSData *data = [@(text) dataUsingEncoding:NSUTF8StringEncoding];
    NSDictionary *value = data
        ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
    return [value isKindOfClass:NSDictionary.class] ? value : nil;
}

static NSString *heartbeat_canonical(dm_device_identity *identity,
                                     NSString *session_id, NSString *game_id,
                                     NSString *timestamp, NSString *nonce,
                                     NSString *release) {
    return [NSString stringWithFormat:
        @"{\"op\":\"session.heartbeat.v1\",\"device_id\":%@,\"release_id\":%@,"
         "\"timestamp\":%@,\"nonce\":%@,\"session_id\":%@,\"game_id\":%@}",
        json_quote(identity->device_id), json_quote(release), timestamp,
        json_quote(nonce), json_quote(session_id), json_quote(game_id)];
}

static void session_store(NSString *token, NSDictionary *payload, NSString *api) {
    pthread_mutex_lock(&g_session_lock);
    snprintf(g_session_token, sizeof g_session_token, "%s", token.UTF8String);
    snprintf(g_session_id, sizeof g_session_id, "%s",
             [payload[@"session_id"] ?: @"" UTF8String]);
    snprintf(g_session_game_id, sizeof g_session_game_id, "%s",
             [payload[@"game_id"] ?: @"" UTF8String]);
    snprintf(g_session_build_family, sizeof g_session_build_family, "%s",
             [payload[@"build_family"] ?: @"" UTF8String]);
    snprintf(g_session_api, sizeof g_session_api, "%s", api.UTF8String);
    g_session_expires = [payload[@"expires_at"] longLongValue];
    int capabilities = 0;
    for (NSString *capability in payload[@"capabilities"]) {
        if ([capability isEqual:@"direct-lan"])
            capabilities |= DM_LAN_AUTH_CAP_DIRECT;
        else if ([capability isEqual:@"eglantine-room-v1"])
            capabilities |= DM_LAN_AUTH_CAP_EGLANTINE;
        else if ([capability isEqual:@"nextendo-v1"])
            capabilities |= DM_LAN_AUTH_CAP_NEXTENDO;
    }
    atomic_store(&g_session_capabilities, capabilities);
    atomic_store(&g_session_active, 1);
    pthread_mutex_unlock(&g_session_lock);
}

static void session_clear(void) {
    pthread_mutex_lock(&g_session_lock);
    g_session_token[0] = g_session_id[0] = g_session_game_id[0] = 0;
    g_session_build_family[0] = g_session_api[0] = 0;
    g_session_expires = 0;
    atomic_store(&g_session_capabilities, 0);
    atomic_store(&g_session_active, 0);
    pthread_mutex_unlock(&g_session_lock);
}

static void *heartbeat_main(void *unused) {
    (void)unused;
    for (;;) {
        pthread_mutex_lock(&g_session_lock);
        BOOL active = atomic_load(&g_session_active);
        long long expires = g_session_expires;
        pthread_mutex_unlock(&g_session_lock);
        if (!active) break;
        long long now = unix_now();
        if (expires <= now + 15) {
            session_clear();
            break;
        }
        long wait = kHeartbeatIntervalSeconds;
        if (expires - now - kSessionExpiryMarginSeconds < wait)
            wait = (long)(expires - now - kSessionExpiryMarginSeconds);
        if (wait < 2) wait = 2;
        sleep((unsigned)wait);
        pthread_mutex_lock(&g_session_lock);
        if (!atomic_load(&g_session_active)) {
            pthread_mutex_unlock(&g_session_lock);
            break;
        }
        NSString *token = @(g_session_token);
        NSString *session_id = @(g_session_id);
        NSString *game_id = @(g_session_game_id);
        NSString *api = @(g_session_api);
        pthread_mutex_unlock(&g_session_lock);
        @autoreleasepool {
            dm_device_identity identity;
            if (!identity_load(&identity)) {
                session_clear();
                break;
            }
            NSString *release = lan_release_id();
            if (!release.length) {
                session_clear();
                identity_free(&identity);
                break;
            }
            NSString *timestamp = [NSString stringWithFormat:@"%lld", unix_now()];
            NSString *nonce = random_nonce();
            NSString *canonical = heartbeat_canonical(&identity, session_id,
                game_id, timestamp, nonce, release);
            NSData *signature = device_signature(&identity, canonical);
            NSString *message = nil;
            long http_status = 0;
            NSDictionary *body = signature ? @{
                @"op": @"session.heartbeat.v1",
                @"device_id": identity.device_id,
                @"release_id": release,
                @"timestamp": @(timestamp.longLongValue),
                @"nonce": nonce,
                @"session_id": session_id,
                @"game_id": game_id,
                @"signature": b64url(signature),
            } : nil;
            NSDictionary *result = body
                ? post_json(api, @"/v1/session/heartbeat", body,
                            &http_status, &message) : nil;
            NSString *new_token = result[@"token"];
            BOOL refreshed = NO;
            if ([new_token isKindOfClass:NSString.class] && new_token.length) {
                char checked[DM_LAN_AUTH_JSON_SIZE];
                if (dm_lan_auth_validate_token(new_token.UTF8String,
                        game_id.UTF8String, g_session_build_family,
                        identity.device_id.UTF8String, checked,
                        sizeof checked) == 0) {
                    NSDictionary *view = parse_validation(checked);
                    if (view) {
                        session_store(new_token, view, api);
                        refreshed = YES;
                    }
                }
            }
            if (!refreshed && (http_status == 401 || http_status == 403)) {
                session_clear();
            }
            (void)token;
            identity_free(&identity);
        }
    }
    return NULL;
}

static int app_signature_valid(void) {
    char executable[PATH_MAX];
    uint32_t size = sizeof executable;
    if (_NSGetExecutablePath(executable, &size)) return 0;
    char resolved[PATH_MAX];
    if (!realpath(executable, resolved)) return 0;
    for (int part = 0; part < 3; part++) {
        char *slash = strrchr(resolved, '/');
        if (!slash) return 0;
        *slash = '\0';
    }
    if (![@(resolved) hasSuffix:@".app"]) return 0;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,
        (const UInt8 *)resolved, strlen(resolved), true);
    if (!url) return 0;
    SecStaticCodeRef code = NULL;
    OSStatus status = SecStaticCodeCreateWithPath(url, kSecCSDefaultFlags, &code);
    CFRelease(url);
    if (status == errSecSuccess) {
        status = SecStaticCodeCheckValidity(code, kSecCSCheckAllArchitectures, NULL);
        CFRelease(code);
    }
    return status == errSecSuccess;
}

static void session_start_once(void) {
    const char *token = getenv("DM_LAN_SESSION");
    const char *game = getenv("DM_GAME_ID");
    const char *build = getenv("DM_LAN_BUILD_FAMILY");
    const char *api = getenv("DM_LAN_AUTH_URL");
    if (!token || !*token || !game || !*game) return;
    char checked[DM_LAN_AUTH_JSON_SIZE];
    dm_device_identity identity;
    if (!identity_load(&identity)) {
        fprintf(stderr, "[lan-auth] cannot load the Keychain device key\n");
        return;
    }
    int valid = dm_lan_auth_validate_token(token, game,
        build && *build ? build : kDefaultBuildFamily.UTF8String,
        NULL, checked, sizeof checked) == 0;
    if (valid) {
        NSDictionary *view = parse_validation(checked);
        BOOL same = [view[@"device_id"] isEqual:identity.device_id];
        if (!same) valid = 0;
    }
    if (valid && !app_signature_valid()) {
        fprintf(stderr, "[lan-auth] app code signature check failed\n");
        valid = 0;
    }
    fprintf(stderr, "[lan-auth] host token check: %s (%s)\n",
            valid ? "valid" : "invalid", identity.device_id.UTF8String);
    identity_free(&identity);
    unsetenv("DM_LAN_SESSION");
    if (valid) {
        NSDictionary *view = parse_validation(checked);
        if (view) {
            session_store(@(token), view,
                api && *api ? @(api) : kDefaultAPI);
            pthread_t thread;
            if (!pthread_create(&thread, NULL, heartbeat_main, NULL)) {
                pthread_detach(thread);
                atomic_store(&g_heartbeat_started, 1);
            }
        }
    }
}

int dm_lan_auth_host_enabled(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, session_start_once);
    if (!atomic_load(&g_session_active)) return 0;
    pthread_mutex_lock(&g_session_lock);
    long long expires = g_session_expires;
    pthread_mutex_unlock(&g_session_lock);
    if (expires > unix_now() + 5) return 1;
    session_clear();
    return 0;
}

int dm_lan_auth_mode_allowed(int eglantine) {
    return dm_lan_auth_capability_allowed(eglantine ? DM_LAN_AUTH_CAP_EGLANTINE
                                                    : DM_LAN_AUTH_CAP_DIRECT);
}

int dm_lan_auth_capability_allowed(int capability) {
    if (!atomic_load(&g_session_active)) return 0;
    int capabilities = atomic_load(&g_session_capabilities);
    return capability != 0 && (capabilities & capability) == capability;
}
