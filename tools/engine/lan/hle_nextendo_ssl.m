#import <Foundation/Foundation.h>
#import <Network/Network.h>
#import <Security/Security.h>

#include "hle.h"
#include "dm_nextendo.h"
#include "dm_nextendo_ssl.h"

#include <arpa/inet.h>
#include <stdatomic.h>
#include <string.h>

enum {
    NX_TLS_OK = 0,
    NX_TLS_BAD_ARGUMENT = 0xe27b,
    NX_TLS_WOULD_BLOCK = 0x1987b,
    NX_TLS_CERT_REFUSED = 0x19e7b,
    NX_TLS_FAILED = 0x1a27b,
};

static NSMapTable<NSValue *, id> *g_connections;
static NSLock *g_connection_lock;
static uint64_t g_next_connection_id;

static void connection_table_init(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        g_connections = [NSMapTable strongToStrongObjectsMapTable];
        g_connection_lock = [NSLock new];
        g_next_connection_id = 1;
    });
}

static NSData *load_ca(void) {
    NSString *path = @(dm_nextendo_ca_file());
    if (!path.length) return nil;
    NSString *pem = [NSString stringWithContentsOfFile:path
                                              encoding:NSUTF8StringEncoding
                                                 error:nil];
    NSRange begin = [pem rangeOfString:@"-----BEGIN CERTIFICATE-----"];
    NSRange end = [pem rangeOfString:@"-----END CERTIFICATE-----"];
    if (begin.location == NSNotFound || end.location == NSNotFound ||
        end.location <= NSMaxRange(begin))
        return nil;
    NSString *body = [pem substringWithRange:
        NSMakeRange(NSMaxRange(begin), end.location - NSMaxRange(begin))];
    body = [[body componentsSeparatedByCharactersInSet:
        [NSCharacterSet whitespaceAndNewlineCharacterSet]]
        componentsJoinedByString:@""];
    NSData *der = [[NSData alloc] initWithBase64EncodedString:body options:0];
    if (!der.length) return nil;
    SecCertificateRef certificate = SecCertificateCreateWithData(NULL,
        (__bridge CFDataRef)der);
    if (!certificate) return nil;
    return [NSData dataWithBytes:&certificate length:sizeof certificate];
}

static SecCertificateRef certificate_from_data(NSData *data) {
    if (data.length != sizeof(SecCertificateRef)) return NULL;
    SecCertificateRef certificate = NULL;
    [data getBytes:&certificate length:sizeof certificate];
    return certificate;
}

@interface NextendoTLSConnection : NSObject
@property(nonatomic) uint64_t identifier;
@property(nonatomic) int guest_fd;
@property(nonatomic) uint32_t verify_option;
@property(nonatomic) int io_mode;
@property(nonatomic) uint32_t option_mask;
@property(nonatomic) uint32_t verify_error;
@property(nonatomic, copy) NSString *host;
@property(nonatomic, copy) NSData *alpn;
@property(nonatomic, strong) nw_connection_t connection;
@property(nonatomic, strong) dispatch_queue_t queue;
@property(nonatomic, strong) dispatch_semaphore_t ready;
@property(nonatomic, strong) NSMutableData *pending_data;
@property(nonatomic) BOOL started;
@property(nonatomic) BOOL ready_state;
@end

@implementation NextendoTLSConnection
@end

static NextendoTLSConnection *connection_for(void *object) {
    connection_table_init();
    if (!object || !dm_nextendo_enabled()) return nil;
    [g_connection_lock lock];
    NextendoTLSConnection *connection =
        [g_connections objectForKey:[NSValue valueWithPointer:object]];
    [g_connection_lock unlock];
    return connection;
}

static void put_connection(void *object, NextendoTLSConnection *connection) {
    connection_table_init();
    [g_connection_lock lock];
    [g_connections setObject:connection forKey:[NSValue valueWithPointer:object]];
    [g_connection_lock unlock];
}

static void remove_connection(void *object) {
    connection_table_init();
    [g_connection_lock lock];
    [g_connections removeObjectForKey:[NSValue valueWithPointer:object]];
    [g_connection_lock unlock];
}

static BOOL filters_nextendo_alpn(NSString *host) {
    NSString *lower = host.lowercaseString;
    return [lower containsString:@"npln"] ||
           [lower isEqualToString:@"gs.nintendo.net"] ||
           [lower hasSuffix:@".gs.nintendo.net"];
}

static void add_alpn(sec_protocol_options_t options, NSData *alpn, NSString *host) {
    const BOOL filter = filters_nextendo_alpn(host);
    const uint8_t *bytes = alpn.bytes;
    NSUInteger offset = 0;
    while (offset < alpn.length) {
        NSUInteger length = bytes[offset++];
        if (!length || offset + length > alpn.length) break;
        NSString *protocol = [[NSString alloc]
            initWithBytes:bytes + offset length:length
                 encoding:NSASCIIStringEncoding];
        if (protocol.length &&
            (!filter || [protocol isEqualToString:@"h2"] ||
             [protocol isEqualToString:@"http/1.1"]))
            sec_protocol_options_add_tls_application_protocol(
                options, protocol.UTF8String);
        offset += length;
    }
}

static BOOL start_connection(NextendoTLSConnection *connection) {
    if (connection.ready_state) return YES;
    if (connection.started) {
        long result = dispatch_semaphore_wait(connection.ready,
            dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC));
        return result == 0 && connection.ready_state;
    }
    char ip[64] = "";
    uint16_t port = 0;
    if (h_lan_network_peer(connection.guest_fd, ip, sizeof ip, &port) ||
        !connection.host.length)
        return NO;
    if (dm_nextendo_trace())
        LOG("[nextendo] TLS %s through %s:%u", connection.host.UTF8String,
            ip, port);
    NSData *ca_data = load_ca();
    SecCertificateRef certificate = certificate_from_data(ca_data);
    if (!certificate) return NO;
    dispatch_queue_t queue = connection.queue;
    __weak NextendoTLSConnection *weak_connection = connection;
    nw_parameters_t parameters = nw_parameters_create_secure_tcp(
        ^(nw_protocol_options_t tls) {
            sec_protocol_options_t sec =
                nw_tls_copy_sec_protocol_options(tls);
            sec_protocol_options_set_tls_server_name(
                sec, connection.host.UTF8String);
            sec_protocol_options_set_min_tls_protocol_version(
                sec, tls_protocol_version_TLSv12);
            if (connection.alpn.length)
                add_alpn(sec, connection.alpn, connection.host);
            CFRetain(certificate);
            sec_protocol_options_set_verify_block(sec,
                ^(sec_protocol_metadata_t metadata, sec_trust_t trust,
                  sec_protocol_verify_complete_t complete) {
                    (void)metadata;
                    SecTrustRef sec_trust = sec_trust_copy_ref(trust);
                    CFArrayRef anchors = CFArrayCreate(NULL,
                        (const void **)&certificate, 1,
                        &kCFTypeArrayCallBacks);
                    SecTrustSetAnchorCertificates(sec_trust, anchors);
                    SecTrustSetAnchorCertificatesOnly(sec_trust, true);
                    SecPolicyRef policy = SecPolicyCreateSSL(
                        true, (__bridge CFStringRef)weak_connection.host);
                    SecTrustSetPolicies(sec_trust, policy);
                    CFErrorRef error = NULL;
                    BOOL trusted = SecTrustEvaluateWithError(
                        sec_trust, &error);
                    if (!trusted)
                        weak_connection.verify_error =
                            NX_TLS_CERT_REFUSED;
                    if (error) CFRelease(error);
                    CFRelease(policy);
                    CFRelease(anchors);
                    CFRelease(sec_trust);
                    complete(trusted);
                }, queue);
        }, NW_PARAMETERS_DEFAULT_CONFIGURATION);
    nw_endpoint_t endpoint = nw_endpoint_create_host(ip,
        @(port).stringValue.UTF8String);
    nw_connection_t native = nw_connection_create(endpoint, parameters);
    if (!native) return NO;
    connection.connection = native;
    connection.ready = dispatch_semaphore_create(0);
    connection.started = YES;
    nw_connection_set_queue(native, queue);
    nw_connection_set_state_changed_handler(native,
        ^(nw_connection_state_t state, nw_error_t error) {
            (void)error;
            if (state == nw_connection_state_ready) {
                connection.ready_state = YES;
                if (dm_nextendo_trace())
                    LOG("[nextendo] TLS %s ready",
                        connection.host.UTF8String);
                dispatch_semaphore_signal(connection.ready);
            } else if (state == nw_connection_state_failed ||
                       state == nw_connection_state_cancelled) {
                if (dm_nextendo_trace())
                    LOG("[nextendo] TLS %s %s", connection.host.UTF8String,
                        state == nw_connection_state_failed ?
                            "failed" : "cancelled");
                if (!connection.ready_state)
                    connection.verify_error = NX_TLS_FAILED;
                dispatch_semaphore_signal(connection.ready);
            }
        });
    nw_connection_start(native);
    long result = dispatch_semaphore_wait(connection.ready,
        dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC));
    return result == 0 && connection.ready_state;
}

static Result nx_create(void *object, void *context) {
    (void)context;
    if (!dm_nextendo_enabled() || !object) return NX_TLS_FAILED;
    NextendoTLSConnection *connection = [NextendoTLSConnection new];
    connection.guest_fd = -1;
    connection.io_mode = 1;
    connection.queue = dispatch_queue_create("org.nxnative.nextendo.tls",
                                              DISPATCH_QUEUE_SERIAL);
    connection.identifier = __sync_fetch_and_add(&g_next_connection_id, 1);
    put_connection(object, connection);
    *(uint64_t *)object = connection.identifier;
    return NX_TLS_OK;
}

static Result nx_destroy(void *object) {
    if (!dm_nextendo_enabled()) return NX_TLS_FAILED;
    NextendoTLSConnection *connection = connection_for(object);
    if (connection.connection) nw_connection_cancel(connection.connection);
    remove_connection(object);
    if (object) *(uint64_t *)object = 0;
    return NX_TLS_OK;
}

static Result nx_set_fd(void *object, int fd) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || fd < 0) return NX_TLS_BAD_ARGUMENT;
    connection.guest_fd = fd;
    return NX_TLS_OK;
}

static Result nx_set_host(void *object, const char *host, unsigned length) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !host || !length || length >= 256)
        return NX_TLS_BAD_ARGUMENT;
    char value[256];
    memcpy(value, host, length);
    value[length] = 0;
    connection.host = @(value);
    return NX_TLS_OK;
}

static Result nx_set_verify(void *object, unsigned verify) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection) return NX_TLS_BAD_ARGUMENT;
    connection.verify_option = verify;
    return NX_TLS_OK;
}

static Result nx_set_io(void *object, int mode) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection) return NX_TLS_BAD_ARGUMENT;
    connection.io_mode = mode;
    return NX_TLS_OK;
}

static Result nx_set_alpn(void *object, const void *data, unsigned size) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !data || !size) return NX_TLS_BAD_ARGUMENT;
    connection.alpn = [NSData dataWithBytes:data length:size];
    if (dm_nextendo_trace()) {
        const uint8_t *bytes = data;
        char hex[3 * 64 + 1];
        unsigned shown = size < 64 ? size : 64;
        for (unsigned i = 0; i < shown; i++)
            snprintf(hex + i * 3, sizeof(hex) - i * 3, "%02x%s",
                     bytes[i], i + 1 < shown ? " " : "");
        LOG("[nextendo][tls] SetAlpn size=%u bytes=%s", size, hex);
    }
    return NX_TLS_OK;
}

static Result nx_get_alpn(void *object, uint32_t *state, uint32_t *out_size,
                          void *buffer, unsigned size) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !state || !out_size || !buffer || !size)
        return NX_TLS_BAD_ARGUMENT;
    *state = 0;
    *out_size = 0;
    if (!connection.ready_state || !connection.connection) return NX_TLS_OK;
    nw_protocol_metadata_t metadata = nw_connection_copy_protocol_metadata(
        connection.connection, nw_protocol_copy_tls_definition());
    if (!metadata) return NX_TLS_OK;
    sec_protocol_metadata_t secure = (sec_protocol_metadata_t)metadata;
    char *protocol = (char *)sec_protocol_metadata_copy_negotiated_protocol(secure);
    if (protocol && *protocol) {
        size_t length = strlen(protocol);
        if (length <= size) {
            memcpy(buffer, protocol, length);
            *out_size = (uint32_t)length;
            *state = 1;
        }
    }
    if (dm_nextendo_trace())
        LOG("[nextendo][tls] GetAlpn state=%u size=%u protocol=%s",
            *state, *out_size, protocol && *protocol ? protocol : "(none)");
    free(protocol);
    return NX_TLS_OK;
}

static Result nx_option(void *object, int option, unsigned flag) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection) return NX_TLS_BAD_ARGUMENT;
    if (option == 0) {
        if (flag) connection.option_mask |= 1u;
        else connection.option_mask &= ~1u;
    }
    return NX_TLS_OK;
}

static Result nx_handshake(void *object, uint32_t *out_size,
                           uint32_t *total_certs) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection) return NX_TLS_BAD_ARGUMENT;
    if (out_size) *out_size = 0;
    if (total_certs) *total_certs = 0;
    if (dm_nextendo_trace())
        LOG("[nextendo][tls] handshake begin host=%s", connection.host.UTF8String);
    if (start_connection(connection)) {
        if (dm_nextendo_trace())
            LOG("[nextendo][tls] handshake ok");
        return NX_TLS_OK;
    }
    if (dm_nextendo_trace())
        LOG("[nextendo][tls] handshake failed verify=%#x",
            connection.verify_error);
    return connection.verify_error == NX_TLS_CERT_REFUSED ?
        NX_TLS_CERT_REFUSED : NX_TLS_FAILED;
}

static Result nx_receive(NextendoTLSConnection *connection, unsigned size,
                         NSMutableData **out_data, BOOL *complete_read) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block NSMutableData *received = [NSMutableData data];
    __block BOOL complete = NO;
    __block BOOL failed = NO;
    nw_connection_receive(connection.connection, 1, size,
        ^(dispatch_data_t content, nw_content_context_t context,
          bool is_complete, nw_error_t error) {
            (void)context;
            if (error) failed = YES;
            if (content) {
                dispatch_data_apply(content,
                    ^bool(dispatch_data_t region, size_t offset,
                          const void *data, size_t length) {
                        (void)region;
                        (void)offset;
                        [received appendBytes:data length:length];
                        return true;
                    });
            }
            complete = is_complete;
            dispatch_semaphore_signal(done);
        });
    if (dispatch_semaphore_wait(done,
            dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)))
        return NX_TLS_WOULD_BLOCK;
    if (failed && !received.length) return NX_TLS_FAILED;
    if (out_data) *out_data = received;
    if (complete_read) *complete_read = complete;
    return NX_TLS_OK;
}

static long nx_read(void *object, void *buffer, unsigned size,
                    uint32_t *out_size, BOOL peek) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !buffer || !size || !out_size)
        return NX_TLS_BAD_ARGUMENT;
    *out_size = 0;
    if (!start_connection(connection)) return NX_TLS_FAILED;
    NSMutableData *received = connection.pending_data;
    BOOL complete_read = NO;
    Result result = NX_TLS_OK;
    if (!received.length) {
        result = nx_receive(connection, size, &received, &complete_read);
        if (result) return result;
        if (peek) connection.pending_data = received;
    }
    NSUInteger count = MIN(received.length, size);
    memcpy(buffer, received.bytes, count);
    *out_size = (uint32_t)count;
    if (!peek && count) {
        if (count == received.length) connection.pending_data = nil;
        else [received replaceBytesInRange:NSMakeRange(0, count) withBytes:NULL length:0];
    }
    if (!count && complete_read) return NX_TLS_OK;
    return NX_TLS_OK;
}

static Result nx_write(void *object, const void *buffer, unsigned size,
                       uint32_t *out_size) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !buffer || !size || !out_size)
        return NX_TLS_BAD_ARGUMENT;
    *out_size = 0;
    if (dm_nextendo_trace()) {
        static _Atomic int reported;
        if (atomic_fetch_add(&reported, 1) < 16) {
            const uint8_t *bytes = buffer;
            char hex[3 * 32 + 1];
            unsigned shown = size < 32 ? size : 32;
            for (unsigned i = 0; i < shown; i++)
                snprintf(hex + i * 3, sizeof(hex) - i * 3, "%02x%s",
                         bytes[i], i + 1 < shown ? " " : "");
            LOG("[nextendo][tls] write size=%u bytes=%s", size, hex);
        }
    }
    if (!start_connection(connection)) return NX_TLS_FAILED;
    NSData *data = [NSData dataWithBytes:buffer length:size];
    dispatch_data_t dispatch = dispatch_data_create(
        data.bytes, data.length, connection.queue, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block BOOL failed = NO;
    nw_connection_send(connection.connection, dispatch, NW_CONNECTION_DEFAULT_MESSAGE_CONTEXT,
                       false, ^(nw_error_t error) {
        failed = error != NULL;
        dispatch_semaphore_signal(done);
    });
    if (dispatch_semaphore_wait(done,
            dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)))
        return NX_TLS_WOULD_BLOCK;
    if (failed) return NX_TLS_FAILED;
    *out_size = size;
    return NX_TLS_OK;
}

static Result nx_pending(void *object, int32_t *out) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !out) return NX_TLS_BAD_ARGUMENT;
    *out = (int32_t)connection.pending_data.length;
    return NX_TLS_OK;
}

static Result nx_verify_error(void *object, uint32_t *out) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!connection || !out) return NX_TLS_BAD_ARGUMENT;
    *out = connection.verify_error;
    connection.verify_error = 0;
    return NX_TLS_OK;
}

HLE_FORCE("nnsslConnectionCreate", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_Create, void *object, void *context) {
    return dm_nextendo_enabled() ? nx_create(object, context) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionDestroy", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_Destroy, void *object) {
    return dm_nextendo_enabled() ? nx_destroy(object) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetSocketDescriptor", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetFd, void *object, int fd, int *out_fd) {
    if (!dm_nextendo_enabled()) return RES_FAIL;
    Result result = nx_set_fd(object, fd);
    if (!result && out_fd) *out_fd = fd;
    return result;
}
HLE_FORCE("nnsslConnectionSetHostName", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetHost, void *object, const char *host, unsigned length) {
    return dm_nextendo_enabled() ? nx_set_host(object, host, length) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetVerifyOption", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetVerify, void *object, unsigned verify) {
    return dm_nextendo_enabled() ? nx_set_verify(object, verify) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetIoMode", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetIo, void *object, int mode) {
    return dm_nextendo_enabled() ? nx_set_io(object, mode) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetNextAlpnProto", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetAlpn, void *object, const void *data, unsigned size) {
    return dm_nextendo_enabled() ? nx_set_alpn(object, data, size) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionGetNextAlpnProto", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_GetAlpn, void *object, uint32_t *state, uint32_t *out_size,
          void *buffer, unsigned size) {
    return dm_nextendo_enabled() ?
        nx_get_alpn(object, state, out_size, buffer, size) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetOption", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetOption, void *object, int option, unsigned flag) {
    return dm_nextendo_enabled() ? nx_option(object, option, flag) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionSetSessionCacheMode", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_SetCache, void *object, int mode) {
    (void)mode;
    return dm_nextendo_enabled() && connection_for(object) ? NX_TLS_OK : RES_FAIL;
}
HLE_FORCE("nnsslConnectionDoHandshakeWithCertBuffer", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_Handshake, void *object, uint32_t *out_size,
          uint32_t *total_certs) {
    return dm_nextendo_enabled() ?
        nx_handshake(object, out_size, total_certs) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionRead", "isolated Nextendo TLS bridge", long,
          h_nx_ssl_Read, void *object, void *buffer, unsigned size,
          uint32_t *out_size) {
    return dm_nextendo_enabled() ?
        nx_read(object, buffer, size, out_size, NO) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionPeek", "isolated Nextendo TLS bridge", long,
          h_nx_ssl_Peek, void *object, void *buffer, unsigned size,
          uint32_t *out_size) {
    return dm_nextendo_enabled() ?
        nx_read(object, buffer, size, out_size, YES) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionWrite", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_Write, void *object, const void *buffer, unsigned size,
          uint32_t *out_size) {
    return dm_nextendo_enabled() ?
        nx_write(object, buffer, size, out_size) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionPending", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_Pending, void *object, int32_t *out) {
    return dm_nextendo_enabled() ? nx_pending(object, out) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionGetVerifyCertError", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_VerifyError, void *object, uint32_t *out) {
    return dm_nextendo_enabled() ? nx_verify_error(object, out) : RES_FAIL;
}
HLE_FORCE("nnsslConnectionGetConnectionId", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_GetId, void *object, uint64_t *out) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!dm_nextendo_enabled() || !connection || !out) return RES_FAIL;
    *out = connection.identifier;
    return NX_TLS_OK;
}
HLE_FORCE("nnsslContextDestroy", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_ContextDestroy, void *context) {
    (void)context;
    return dm_nextendo_enabled() ? NX_TLS_OK : RES_FAIL;
}
HLE_FORCE("nnsslContextGetContextId", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_ContextId, void *context, uint64_t *out) {
    (void)context;
    if (!dm_nextendo_enabled() || !out) return RES_FAIL;
    *out = 1;
    return NX_TLS_OK;
}

HLE_FORCE("_ZN2nn3ssl10Connection6CreateEPNS0_7ContextE", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppCreate, void *object, void *context) {
    return dm_nextendo_enabled() ? nx_create(object, context) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection7DestroyEv", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppDestroy, void *object) {
    return dm_nextendo_enabled() ? nx_destroy(object) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection11DoHandshakeEv", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppHandshake, void *object) {
    return dm_nextendo_enabled() ? nx_handshake(object, NULL, NULL) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection11SetHostNameEPKcj", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppHost, void *object, const char *host, unsigned length) {
    return dm_nextendo_enabled() ? nx_set_host(object, host, length) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection9SetIoModeENS1_6IoModeE", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppIo, void *object, int mode) {
    return dm_nextendo_enabled() ? nx_set_io(object, mode) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection19SetSessionCacheModeENS1_16SessionCacheModeE", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppCache, void *object, int mode) {
    (void)mode;
    return dm_nextendo_enabled() && connection_for(object) ? NX_TLS_OK : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection19SetSocketDescriptorEi", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppFd, void *object, int fd) {
    return dm_nextendo_enabled() ? nx_set_fd(object, fd) : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection12GetLastErrorEPNS_6ResultE", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppLastError, void *object, uint32_t *out) {
    NextendoTLSConnection *connection = connection_for(object);
    if (!dm_nextendo_enabled() || !connection || !out) return RES_FAIL;
    *out = 0;
    return NX_TLS_OK;
}
HLE_FORCE("_ZN2nn3ssl10Connection18GetVerifyCertErrorEPNS_6ResultE", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppVerifyError, void *object, uint32_t *out) {
    Result result = nx_verify_error(object, out);
    return dm_nextendo_enabled() ? result : RES_FAIL;
}
HLE_FORCE("_ZN2nn3ssl10Connection4PeekEPcPij", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppPeek, void *object, char *buffer, int *out_size,
          unsigned size) {
    if (!dm_nextendo_enabled()) return RES_FAIL;
    uint32_t copied = 0;
    Result result = (Result)nx_read(object, buffer, size, &copied, YES);
    if (out_size) *out_size = (int)copied;
    return result;
}
HLE_FORCE("_ZN2nn3ssl10Connection4PollEPNS1_9PollEventES3_j", "isolated Nextendo TLS bridge", Result,
          h_nx_ssl_CppPoll, void *object, void *out_event, void *in_event,
          unsigned timeout) {
    (void)timeout;
    if (!dm_nextendo_enabled() || !connection_for(object)) return RES_FAIL;
    if (out_event && in_event)
        *(uint32_t *)out_event = *(const uint32_t *)in_event;
    return NX_TLS_OK;
}
HLE_FORCE("_ZN2nn3ssl10Connection4ReadEPcj", "isolated Nextendo TLS bridge", int,
          h_nx_ssl_CppRead, void *object, char *buffer, unsigned size) {
    if (!dm_nextendo_enabled()) return -1;
    uint32_t copied = 0;
    Result result = (Result)nx_read(object, buffer, size, &copied, NO);
    return result == NX_TLS_OK ? (int)copied : -1;
}
HLE_FORCE("_ZN2nn3ssl10Connection5WriteEPKcj", "isolated Nextendo TLS bridge", int,
          h_nx_ssl_CppWrite, void *object, const char *buffer, unsigned size) {
    if (!dm_nextendo_enabled()) return -1;
    uint32_t copied = 0;
    Result result = nx_write(object, buffer, size, &copied);
    return result == NX_TLS_OK ? (int)copied : -1;
}
