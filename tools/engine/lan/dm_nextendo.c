#include "dm_nextendo.h"

#include "dm_lan_auth.h"
#include "dm_lan_config.h"

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static const char *value(const char *key) {
    const char *v = getenv(key);
    return v && *v ? v : "";
}

int dm_nextendo_enabled(void) {
    const char *on = getenv("DM_NEXTENDO");
    if (!on || strcmp(on, "1") || dm_lan_config_mode() != DM_LAN_MODE_NEXTENDO) return 0;
    if (!dm_lan_auth_host_enabled()) return 0;
    return dm_lan_auth_capability_allowed(DM_LAN_AUTH_CAP_NEXTENDO);
}

int dm_nextendo_trace(void) {
    static int enabled = -1;
    if (enabled < 0) {
        const char *value = getenv("DM_NEXTENDO_TRACE");
        enabled = value && !strcmp(value, "1");
    }
    return enabled;
}

const char *dm_nextendo_server_host(void) { return value("DM_NEXTENDO_SERVER_HOST"); }
const char *dm_nextendo_nat_host(void) { return value("DM_NEXTENDO_NAT_HOST"); }
const char *dm_nextendo_nex_token(void) { return value("DM_NEXTENDO_NEX_TOKEN"); }
const char *dm_nextendo_ca_file(void) { return value("DM_NEXTENDO_CA_FILE"); }

int dm_nextendo_username(char *out, size_t capacity) {
    const char *name = value("DM_NEXTENDO_USERNAME");
    if (!name[0] || !out || !capacity) return -1;
    int written = snprintf(out, capacity, "%s", name);
    return written >= 0 && (size_t)written < capacity ? 0 : -1;
}

static uint64_t parse_account(const char *text) {
    if (!text || !*text || strlen(text) > 16) return 0;
    uint64_t value = 0;
    for (const char *p = text; *p; p++) {
        if (!isxdigit((unsigned char)*p)) return 0;
        value = (value << 4) | (uint64_t)(isdigit((unsigned char)*p)
            ? *p - '0' : (tolower((unsigned char)*p) - 'a' + 10));
    }
    return value;
}

uint64_t dm_nextendo_account_id(void) {
    uint64_t account = parse_account(value("DM_NEXTENDO_ACCOUNT_ID"));
    if (account) return account;
    const char *pid = value("DM_NEXTENDO_PID");
    uint64_t id = pid[0] ? strtoull(pid, NULL, 10) : 0x4e53412d2d6964ull;
    return id ? id : 1;
}

static size_t b64url(const unsigned char *data, size_t size, char *out, size_t capacity) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    size_t used = 0;
    for (size_t i = 0; i < size; i += 3) {
        unsigned value = (unsigned)data[i] << 16;
        int bytes = 1;
        if (i + 1 < size) {
            value |= (unsigned)data[i + 1] << 8;
            bytes++;
        }
        if (i + 2 < size) {
            value |= data[i + 2];
            bytes++;
        }
        int chars = bytes + 1;
        for (int c = 0; c < chars; c++) {
            if (used + 1 >= capacity) return 0;
            out[used++] = alphabet[(value >> (18 - 6 * c)) & 63];
        }
    }
    out[used] = 0;
    return used;
}

static void random_bytes(unsigned char *data, size_t size) {
    arc4random_buf(data, size);
}

static void format_hex(const unsigned char *data, size_t size, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < size; i++) {
        out[i * 2] = hex[data[i] >> 4];
        out[i * 2 + 1] = hex[data[i] & 15];
    }
    out[size * 2] = 0;
}

static void format_uuid(const unsigned char *data, char out[37]) {
    snprintf(out, 37,
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7],
        data[8], data[9], data[10], data[11], data[12], data[13], data[14], data[15]);
}

static pthread_once_t g_signing_key_once = PTHREAD_ONCE_INIT;
static SecKeyRef g_signing_key;
static pthread_once_t g_device_id_once = PTHREAD_ONCE_INIT;
static unsigned char g_device_id[16];

static void create_signing_key(void) {
    CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    if (!attributes) return;
    int bits = 2048;
    CFNumberRef key_size = CFNumberCreate(
        kCFAllocatorDefault, kCFNumberIntType, &bits);
    if (!key_size) {
        CFRelease(attributes);
        return;
    }
    CFDictionarySetValue(attributes, kSecAttrKeyType, kSecAttrKeyTypeRSA);
    CFDictionarySetValue(attributes, kSecAttrKeySizeInBits, key_size);
    CFDictionarySetValue(attributes, kSecAttrIsPermanent, kCFBooleanFalse);
    CFErrorRef error = NULL;
    g_signing_key = SecKeyCreateRandomKey(attributes, &error);
    if (error) CFRelease(error);
    CFRelease(key_size);
    CFRelease(attributes);
}

static size_t sign_rs256(const char *input, char *out, size_t capacity) {
    if (!input || !out || !capacity) return 0;
    pthread_once(&g_signing_key_once, create_signing_key);
    if (!g_signing_key) return 0;
    CFDataRef message = CFDataCreate(
        kCFAllocatorDefault, (const UInt8 *)input, (CFIndex)strlen(input));
    if (!message) return 0;
    CFErrorRef error = NULL;
    CFDataRef signature = SecKeyCreateSignature(
        g_signing_key, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA256,
        message, &error);
    CFRelease(message);
    if (error) CFRelease(error);
    if (!signature) return 0;
    size_t encoded = b64url(
        CFDataGetBytePtr(signature), (size_t)CFDataGetLength(signature),
        out, capacity);
    CFRelease(signature);
    return encoded;
}

static void create_device_id(void) {
    random_bytes(g_device_id, sizeof g_device_id);
}

size_t dm_nextendo_id_token(char *out, size_t capacity) {
    if (!out || capacity < 512 || !dm_nextendo_enabled()) return 0;
    const char *nex = dm_nextendo_nex_token();
    if (strncmp(nex, "nx2", 3)) return 0;
    unsigned char jti[16], subject[16], bs_device[16];
    random_bytes(jti, sizeof jti);
    random_bytes(subject, sizeof subject);
    random_bytes(bs_device, sizeof bs_device);
    pthread_once(&g_device_id_once, create_device_id);
    char jti_text[37], device_text[37], subject_text[33], bs_device_text[33];
    char signature_text[512];
    format_uuid(jti, jti_text);
    format_uuid(g_device_id, device_text);
    format_hex(subject, sizeof subject, subject_text);
    format_hex(bs_device, sizeof bs_device, bs_device_text);

    // Nextendo NEX accepts this BAAS-shaped token when "nnex" carries the
    // account's nx2 proof. The RSA key is per-process and never persisted.
    const char *header =
        "{\"alg\":\"RS256\",\"kid\":\"nextendo-baas-key-1\","
        "\"typ\":\"id_token\","
        "\"jku\":\"https://e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com/1.0.0/certificates\"}";
    const char *version = value("DM_NEXTENDO_GAME_VERSION");
    if (!version[0]) version = "1.8.0";
    long long now = (long long)time(NULL);
    char claims[4096];
    int claims_size = snprintf(claims, sizeof claims,
        "{\"iss\":\"https://e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com\","
        "\"aud\":\"ed9e2f05d286f7b8\",\"sub\":\"%s\",\"typ\":\"id_token\","
        "\"iat\":%lld,\"exp\":%lld,"
        "\"jku\":\"https://e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com/1.0.0/certificates\","
        "\"jti\":\"%s\",\"di\":\"%s\",\"sn\":\"XAW10000000000\","
        "\"bs:did\":\"%s\","
        "\"nintendo\":{\"dt\":\"NX Prod 1\",\"pc\":\"HAC\",\"di\":\"%s\","
        "\"sn\":\"XAW10000000000\",\"ist\":false},"
        "\"nnex\":\"%s\",\"tv\":\"%s\",\"hm\":true}",
        subject_text, now, now + 3 * 3600, jti_text, device_text,
        bs_device_text, device_text, nex, version);
    if (claims_size <= 0 || (size_t)claims_size >= sizeof claims) return 0;

    char header64[256], claims64[6000];
    if (!b64url((const unsigned char *)header, strlen(header), header64, sizeof header64) ||
        !b64url((const unsigned char *)claims, (size_t)claims_size, claims64, sizeof claims64))
        return 0;
    char input[6500];
    int input_size = snprintf(input, sizeof input, "%s.%s", header64, claims64);
    if (input_size <= 0 || (size_t)input_size >= sizeof input) return 0;
    if (!sign_rs256(input, signature_text, sizeof signature_text)) return 0;
    int written = snprintf(out, capacity, "%s.%s", input, signature_text);
    return written > 0 && (size_t)written < capacity ? (size_t)written : 0;
}

static uint16_t icmp_checksum(const uint8_t *data, size_t size) {
    uint32_t sum = 0;
    for (size_t i = 0; i + 1 < size; i += 2)
        sum += ((uint16_t)data[i] << 8) | data[i + 1];
    if (size & 1) sum += (uint16_t)data[size - 1] << 8;
    while (sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
    return (uint16_t)~sum;
}

enum {
    NEXTENDO_PING_SAMPLES = 5,
    NEXTENDO_LOSS_HISTORY = 100,
};

static pthread_mutex_t g_probe_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_probe_results[NEXTENDO_LOSS_HISTORY];
static unsigned g_probe_used;
static unsigned g_probe_next;
static _Atomic unsigned g_connect_successes;
static _Atomic unsigned g_connect_failures;

int dm_nextendo_network_probe(unsigned *ping_ms, unsigned *loss_permille) {
    if (ping_ms) *ping_ms = 0;
    if (loss_permille) *loss_permille = 0;
    const char *host = dm_nextendo_server_host();
    if (!host || !*host) return 0;
    struct sockaddr_in target = {.sin_family = AF_INET};
    if (inet_pton(AF_INET, host, &target.sin_addr) != 1) {
        struct addrinfo hints = {
            .ai_family = AF_INET,
            .ai_socktype = SOCK_DGRAM,
        };
        struct addrinfo *resolved = NULL;
        if (getaddrinfo(host, NULL, &hints, &resolved) || !resolved) return 0;
        memcpy(&target, resolved->ai_addr,
               resolved->ai_addrlen < sizeof target ?
                   resolved->ai_addrlen : sizeof target);
        freeaddrinfo(resolved);
    }
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
    if (fd < 0) return 0;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    unsigned received = 0, sent = 0;
    uint64_t total_ns = 0;
    uint16_t identifier = (uint16_t)(getpid() & 0xffff);
    for (unsigned sequence = 0; sequence < NEXTENDO_PING_SAMPLES; sequence++) {
        uint8_t packet[8] = {
            8, 0, 0, 0,
            (uint8_t)(identifier >> 8), (uint8_t)identifier,
            (uint8_t)(sequence >> 8), (uint8_t)sequence,
        };
        uint16_t checksum = icmp_checksum(packet, sizeof packet);
        packet[2] = (uint8_t)(checksum >> 8);
        packet[3] = (uint8_t)checksum;
        struct timespec start, finish;
        clock_gettime(CLOCK_MONOTONIC, &start);
        if (sendto(fd, packet, sizeof packet, 0,
                   (struct sockaddr *)&target, sizeof target) < 0) {
            usleep(20000);
            continue;
        }
        sent++;
        struct pollfd waiting = {.fd = fd, .events = POLLIN};
        if (poll(&waiting, 1, 400) > 0) {
            uint8_t reply[512];
            ssize_t size = recv(fd, reply, sizeof reply, 0);
            size_t offset = 0;
            if (size >= 28 && reply[0] >> 4 == 4)
                offset = (reply[0] & 0x0f) * 4;
            if (size >= (ssize_t)(offset + 8) &&
                reply[offset] == 0 && reply[offset + 1] == 0) {
                clock_gettime(CLOCK_MONOTONIC, &finish);
                int64_t elapsed =
                    (finish.tv_sec - start.tv_sec) * 1000000000ll +
                    finish.tv_nsec - start.tv_nsec;
                if (elapsed >= 0) {
                    received++;
                    total_ns += (uint64_t)elapsed;
                }
            }
        }
        usleep(20000);
    }
    close(fd);
    if (!sent) return 0;
    uint8_t samples[NEXTENDO_PING_SAMPLES];
    for (unsigned i = 0; i < NEXTENDO_PING_SAMPLES; i++)
        samples[i] = i < received ? 1 : 0;
    pthread_mutex_lock(&g_probe_lock);
    for (unsigned i = 0; i < NEXTENDO_PING_SAMPLES; i++) {
        g_probe_results[g_probe_next] = samples[i];
        g_probe_next = (g_probe_next + 1) % NEXTENDO_LOSS_HISTORY;
        if (g_probe_used < NEXTENDO_LOSS_HISTORY) g_probe_used++;
    }
    unsigned lost = 0;
    for (unsigned i = 0; i < g_probe_used; i++)
        lost += !g_probe_results[i];
    if (loss_permille)
        *loss_permille = g_probe_used ?
            (unsigned)((uint64_t)lost * 1000 / g_probe_used) : 0;
    pthread_mutex_unlock(&g_probe_lock);
    if (ping_ms && received)
        *ping_ms = (unsigned)((total_ns / received + 500000) / 1000000);
    return 1;
}

void dm_nextendo_connect_result(int success) {
    if (success) {
        atomic_fetch_add(&g_connect_successes, 1);
    } else if (atomic_load(&g_connect_successes)) {
        atomic_fetch_add(&g_connect_failures, 1);
    }
}

unsigned dm_nextendo_reconnect_count(void) {
    return atomic_load(&g_connect_failures);
}
