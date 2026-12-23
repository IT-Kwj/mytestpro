/* LAN-only replacement for the offline BSD socket service. */
#include "hle.h"
#include "dm_lan.h"
#include "dm_lan_socket.h"
#include "dm_nextendo.h"
#include "dm_nextendo_dns.h"
#include "dm_nextendo_ssl.h"

#include <arpa/inet.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int dm_sk_errno(void);

static pthread_mutex_t g_socket_lock = PTHREAD_MUTEX_INITIALIZER;
static dm_lan_sockets *g_sockets;
static _Atomic int g_socket_initialized;

extern dm_lan *h_lan_ldn_instance(void);

void h_lan_socket_forget(dm_lan *lan) {
    pthread_mutex_lock(&g_socket_lock);
    dm_lan_sockets_forget_lan(g_sockets, lan);
    pthread_mutex_unlock(&g_socket_lock);
}

static int socket_trace(void) {
    if (dm_nextendo_trace()) return 1;
#ifdef DM_LAN_RELEASE
    return 0;
#else
    static _Atomic int enabled = -1;
    int value = atomic_load(&enabled);
    if (value < 0) {
        const char *trace = getenv("DM_LDN_TRACE");
        value = trace && *trace == '1';
        atomic_store(&enabled, value);
    }
    return value;
#endif
}

#define SOCKET_TRACE(...) do { if (socket_trace()) LOG("[lan] socket: " __VA_ARGS__); } while (0)

static void trace_address(const void *address, unsigned size, char *out, size_t capacity) {
    snprintf(out, capacity, "-");
    if (!address || size < 8) return;
    const uint8_t *bytes = address;
    if (bytes[1] != AF_INET) return;
    char ip[INET_ADDRSTRLEN] = "0.0.0.0";
    inet_ntop(AF_INET, bytes + 4, ip, sizeof(ip));
    unsigned port = (unsigned)bytes[2] << 8 | bytes[3];
    snprintf(out, capacity, "%s:%u", ip, port);
}

static void set_guest_errno(int error) {
    static int *(*errno_location)(void);
    if (!errno_location)
        errno_location = (int *(*)(void))guest_sym("__errno_location");
    if (!errno_location) return;
    int *value = errno_location();
    if (value) *value = error;
}

static int guest_result_int(int result) {
    if (result < 0) set_guest_errno(dm_sk_errno());
    return result;
}

static long guest_result_long(long result) {
    if (result < 0) set_guest_errno(dm_sk_errno());
    return result;
}

static void trace_bytes(const void *data, unsigned long size, char *out, size_t capacity) {
    out[0] = '\0';
    if (!data || !size) return;
    const uint8_t *bytes = data;
    unsigned long shown = size < 32 ? size : 32;
    for (unsigned long i = 0; i < shown; i++)
        snprintf(out + i * 3, capacity - i * 3, "%02x%s", bytes[i], i + 1 < shown ? " " : "");
}

static int socket_network_enabled(void) {
    return dm_lan_enabled() || dm_nextendo_enabled();
}

static pthread_mutex_t g_grpc_alloc_lock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_grpc_malloc, g_grpc_realloc, g_grpc_free;
static uint64_t g_global_malloc, g_global_realloc, g_global_free;

typedef struct grpc_allocation {
    void *pointer;
    struct grpc_allocation *next;
} grpc_allocation;

enum { GRPC_ALLOC_BUCKETS = 4096 };
static grpc_allocation *g_grpc_allocations[GRPC_ALLOC_BUCKETS];

static int grpc_allocator_uses_host(void) {
    const char *host = getenv("DM_NEXTENDO_GRPC_HOST_ALLOC");
    return host && !strcmp(host, "1");
}

static size_t grpc_bucket(const void *pointer) {
    uintptr_t value = (uintptr_t)pointer;
    value ^= value >> 17;
    value *= (uintptr_t)0xed5ad4bbu;
    value ^= value >> 11;
    return value & (GRPC_ALLOC_BUCKETS - 1);
}

static grpc_allocation *grpc_unlink_locked(void *pointer) {
    size_t bucket = grpc_bucket(pointer);
    grpc_allocation *previous = NULL;
    for (grpc_allocation *it = g_grpc_allocations[bucket]; it;
         previous = it, it = it->next) {
        if (it->pointer != pointer) continue;
        if (previous) previous->next = it->next;
        else g_grpc_allocations[bucket] = it->next;
        return it;
    }
    return NULL;
}

static void grpc_link_locked(grpc_allocation *record) {
    size_t bucket = grpc_bucket(record->pointer);
    record->next = g_grpc_allocations[bucket];
    g_grpc_allocations[bucket] = record;
}

static void *nextendo_grpc_malloc_serialized(size_t size) {
    if (grpc_allocator_uses_host()) {
        void *result = malloc(size);
        grpc_allocation *record = result ? malloc(sizeof(*record)) : NULL;
        if (!result) return NULL;
        if (!record) {
            free(result);
            return NULL;
        }
        record->pointer = result;
        pthread_mutex_lock(&g_grpc_alloc_lock);
        grpc_link_locked(record);
        pthread_mutex_unlock(&g_grpc_alloc_lock);
        return result;
    }
    pthread_mutex_lock(&g_grpc_alloc_lock);
    void *result = ((void *(*)(size_t, size_t, size_t, size_t))g_grpc_malloc)(
        size, 0, 0, 0);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
    return result;
}

static void *nextendo_grpc_realloc_serialized(void *allocation, size_t size) {
    if (grpc_allocator_uses_host()) {
        if (!allocation) return nextendo_grpc_malloc_serialized(size);
        pthread_mutex_lock(&g_grpc_alloc_lock);
        grpc_allocation *record = grpc_unlink_locked(allocation);
        if (record) {
            if (!size) {
                pthread_mutex_unlock(&g_grpc_alloc_lock);
                free(allocation);
                free(record);
                return NULL;
            }
            void *result = realloc(allocation, size);
            if (result) {
                record->pointer = result;
                grpc_link_locked(record);
            } else {
                record->pointer = allocation;
                grpc_link_locked(record);
            }
            pthread_mutex_unlock(&g_grpc_alloc_lock);
            return result;
        }
        void *result = ((void *(*)(void *, size_t, size_t, size_t))g_grpc_realloc)(
            allocation, size, 0, 0);
        pthread_mutex_unlock(&g_grpc_alloc_lock);
        return result;
    }
    pthread_mutex_lock(&g_grpc_alloc_lock);
    void *result = ((void *(*)(void *, size_t, size_t, size_t))g_grpc_realloc)(
        allocation, size, 0, 0);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
    return result;
}

static void nextendo_grpc_free_serialized(void *allocation) {
    if (grpc_allocator_uses_host()) {
        pthread_mutex_lock(&g_grpc_alloc_lock);
        grpc_allocation *record = grpc_unlink_locked(allocation);
        if (record) {
            pthread_mutex_unlock(&g_grpc_alloc_lock);
            free(allocation);
            free(record);
            return;
        }
        ((void (*)(void *, size_t, size_t, size_t))g_grpc_free)(
            allocation, 0, 0, 0);
        pthread_mutex_unlock(&g_grpc_alloc_lock);
        return;
    }
    pthread_mutex_lock(&g_grpc_alloc_lock);
    ((void (*)(void *, size_t, size_t, size_t))g_grpc_free)(
        allocation, 0, 0, 0);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
}

static void *nextendo_global_malloc_serialized(size_t size) {
    pthread_mutex_lock(&g_grpc_alloc_lock);
    void *result = ((void *(*)(size_t))g_global_malloc)(size);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
    return result;
}

static void *nextendo_global_realloc_serialized(void *allocation, size_t size) {
    pthread_mutex_lock(&g_grpc_alloc_lock);
    void *result = ((void *(*)(void *, size_t))g_global_realloc)(
        allocation, size);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
    return result;
}

static void nextendo_global_free_serialized(void *allocation) {
    pthread_mutex_lock(&g_grpc_alloc_lock);
    ((void (*)(void *))g_global_free)(allocation);
    pthread_mutex_unlock(&g_grpc_alloc_lock);
}

static void nextendo_serialize_global_allocator(module_t *main_module) {
    volatile uint64_t *allocate = (volatile uint64_t *)(
        main_module->base + 0x3705878);
    volatile uint64_t *reallocate = (volatile uint64_t *)(
        main_module->base + 0x3705880);
    volatile uint64_t *release = (volatile uint64_t *)(
        main_module->base + 0x3705888);
    g_global_malloc = *allocate;
    g_global_realloc = *reallocate;
    g_global_free = *release;
    if (!g_global_malloc || !g_global_realloc || !g_global_free) return;
    *allocate = (uint64_t)(uintptr_t)nextendo_global_malloc_serialized;
    *reallocate = (uint64_t)(uintptr_t)nextendo_global_realloc_serialized;
    *release = (uint64_t)(uintptr_t)nextendo_global_free_serialized;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    LOG("[nextendo] global allocator serialized for NPLN object lifetime");
}

static void nextendo_serialize_grpc_allocator(void) {
    static int installed;
    if (installed || !dm_nextendo_enabled()) return;
    const char *passthrough = getenv("DM_NEXTENDO_GRPC_ALLOC_PASSTHROUGH");
    if (passthrough && !strcmp(passthrough, "1")) {
        installed = 1;
        LOG("[nextendo] gRPC allocator passthrough");
        return;
    }
    module_t *main_module = NULL;
    for (int i = 0; i < g_nmod; i++)
        if (!strcmp(g_mod[i].name, "main")) main_module = &g_mod[i];
    if (!main_module || main_module->size <= 0x3700de0) return;
    volatile uint64_t *allocate = (volatile uint64_t *)(
        main_module->base + 0x3700dc0);
    volatile uint64_t *reallocate = (volatile uint64_t *)(
        main_module->base + 0x3700dd0);
    volatile uint64_t *release = (volatile uint64_t *)(
        main_module->base + 0x3700dd8);
    g_grpc_malloc = *allocate;
    g_grpc_realloc = *reallocate;
    g_grpc_free = *release;
    if (!g_grpc_malloc || !g_grpc_realloc || !g_grpc_free) return;
    *allocate = (uint64_t)(uintptr_t)nextendo_grpc_malloc_serialized;
    *reallocate = (uint64_t)(uintptr_t)nextendo_grpc_realloc_serialized;
    *release = (uint64_t)(uintptr_t)nextendo_grpc_free_serialized;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    nextendo_serialize_global_allocator(main_module);
    installed = 1;
    LOG("[nextendo] gRPC allocator isolated on %s heap",
        grpc_allocator_uses_host() ? "the host" : "the game");
}

static int timespec_valid(const struct timespec *value) {
    return value && value->tv_nsec >= 0 && value->tv_nsec < 1000000000L;
}

static int64_t deadline_on_clock(const struct timespec *deadline,
                                 const struct timespec *from,
                                 const struct timespec *to,
                                 struct timespec *out) {
    __int128 remaining =
        ((__int128)deadline->tv_sec - from->tv_sec) * 1000000000 +
        deadline->tv_nsec - from->tv_nsec;
    if (remaining < 0) remaining = 0;
    if (remaining > INT64_MAX) remaining = INT64_MAX;
    int64_t nanoseconds = to->tv_nsec + (int64_t)(remaining % 1000000000);
    __int128 seconds =
        (__int128)to->tv_sec + (int64_t)(remaining / 1000000000) +
        nanoseconds / 1000000000;
    out->tv_sec = seconds > INT64_MAX ? INT64_MAX : (time_t)seconds;
    out->tv_nsec = (long)(nanoseconds % 1000000000);
    return (int64_t)remaining;
}

HLE_FORCE("pthread_cond_timedwait",
          "Nextendo gRPC realtime deadline converted to the SDK monotonic clock",
          int, h_lan_pthread_cond_timedwait,
          void *condition, void *mutex, const struct timespec *deadline) {
    enum {
        NEXTENDO_CLOCK_MONOTONIC = 1,
        NEXTENDO_EAGAIN = 11,
        NEXTENDO_ETIMEDOUT = 110,
    };
    static void *original;
    static void *clockwait;
    if (!original) original = guest_sym("pthread_cond_timedwait");
    if (!clockwait) clockwait = guest_sym("pthread_cond_clockwait");

    void *caller = __builtin_return_address(0);
    module_t *module = module_of(caller);
    uint64_t offset = module ? (uint64_t)((const uint8_t *)caller - module->base) : 0;
    if (dm_nextendo_enabled() && clockwait && module &&
        !strcmp(module->name, "main") && offset == 0x111232c &&
        timespec_valid(deadline)) {
        struct timespec realtime, monotonic, converted;
        if (!clock_gettime(CLOCK_REALTIME, &realtime) &&
            !clock_gettime(CLOCK_MONOTONIC, &monotonic)) {
            static _Atomic int reported;
            int report = atomic_fetch_add(&reported, 1) < 8;
            int deadline_is_monotonic = deadline->tv_sec < realtime.tv_sec / 2;
            const struct timespec *wait_deadline;
            int64_t remaining;
            if (deadline_is_monotonic) {
                converted = *deadline;
                remaining = deadline_on_clock(
                    deadline, &monotonic, &monotonic, &converted);
                wait_deadline = deadline;
            } else {
                remaining = deadline_on_clock(
                    deadline, &realtime, &monotonic, &converted);
                wait_deadline = &converted;
            }
            if (report && dm_nextendo_trace())
                LOG("[nextendo] gRPC timed wait %s deadline=%lld.%09ld "
                    "remaining=%lld ms",
                    deadline_is_monotonic ? "monotonic" : "realtime",
                    (long long)deadline->tv_sec, deadline->tv_nsec,
                    (long long)(remaining / 1000000));
            if (!remaining) return NEXTENDO_ETIMEDOUT;
            int result = ((int (*)(void *, void *, int,
                                   const struct timespec *))clockwait)(
                condition, mutex, NEXTENDO_CLOCK_MONOTONIC, wait_deadline);
            if (report && dm_nextendo_trace())
                LOG("[nextendo] gRPC timed wait -> %d", result);
            if (result != 0 && result != NEXTENDO_EAGAIN &&
                result != NEXTENDO_ETIMEDOUT)
                return NEXTENDO_ETIMEDOUT;
            return result;
        }
    }
    if (!original) return EINVAL;
    return ((int (*)(void *, void *, const struct timespec *))original)(
        condition, mutex, deadline);
}

HLE_FORCE("pthread_cond_signal", "Nextendo gRPC executor wake", int,
          h_lan_pthread_cond_signal, void *condition) {
    static int (*original)(void *);
    if (!original) original = guest_sym("pthread_cond_signal");
    return original ? original(condition) : EINVAL;
}

HLE_FORCE("pthread_cond_broadcast", "Nextendo gRPC executor wake", int,
          h_lan_pthread_cond_broadcast, void *condition) {
    static int (*original)(void *);
    if (!original) original = guest_sym("pthread_cond_broadcast");
    return original ? original(condition) : EINVAL;
}

HLE_FORCE("pthread_cond_wait", "Nextendo gRPC executor wait", int,
          h_lan_pthread_cond_wait, void *condition, void *mutex) {
    static int (*original)(void *, void *);
    if (!original) original = guest_sym("pthread_cond_wait");
    return original ? original(condition, mutex) : EINVAL;
}

HLE_FORCE("_ZTHN9grpc_core7ExecCtx9exec_ctx_E",
          "gRPC thread-local ExecCtx has a constant initializer",
          void, h_lan_grpc_tls_exec, void) {}
HLE_FORCE("_ZTHN9grpc_core26ApplicationCallbackExecCtx18callback_exec_ctx_E",
          "gRPC application callback TLS has a constant initializer",
          void, h_lan_grpc_tls_callback, void) {}

HLE_FORCE("clock_gettime", "host POSIX clocks; Nextendo gRPC deadlines need them", int,
          h_lan_clock_gettime, int clock_id, struct timespec *value) {
    clockid_t host_id;
    switch (clock_id) {
    case 0: host_id = CLOCK_REALTIME; break;
    case 1: host_id = CLOCK_MONOTONIC; break;
    case 4: host_id = CLOCK_MONOTONIC_RAW; break;
    default: return -1;
    }
    int result = clock_gettime(host_id, value);
    if (dm_nextendo_trace()) {
        static _Atomic int reported;
        int count = atomic_fetch_add(&reported, 1);
        if (count < 24)
            LOG("[nextendo] clock_gettime(%d) -> %d (%lld.%09ld)",
                clock_id, result, value ? (long long)value->tv_sec : 0,
                value ? value->tv_nsec : 0);
    }
    return result;
}

static dm_lan_sockets *lan_sockets(void) {
    if (!socket_network_enabled()) return NULL;
    pthread_mutex_lock(&g_socket_lock);
    if (!g_sockets) {
        g_sockets = dm_lan_sockets_create();
        dm_lan_sockets_use_lan(g_sockets, h_lan_ldn_instance());
    } else {
        dm_lan_sockets_use_lan(g_sockets, h_lan_ldn_instance());
    }
    dm_lan_sockets *sockets = g_sockets;
    pthread_mutex_unlock(&g_socket_lock);
    return sockets;
}

static int unavailable(void) {
    return -1;
}

static long unavailable_long(void) {
    return -1;
}

int h_lan_network_peer(int guest_fd, char *host, size_t capacity,
                       uint16_t *port) {
    dm_lan_sockets *sockets = lan_sockets();
    if (!sockets || !host || !capacity) return -1;
    uint8_t address[128] = {0};
    unsigned size = sizeof address;
    if (dm_lan_sock_name(sockets, guest_fd, address, &size, 1)) return -1;
    if (size < 8 || address[1] != AF_INET) return -1;
    char ip[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, address + 4, ip, sizeof ip)) return -1;
    int written = snprintf(host, capacity, "%s", ip);
    if (written < 0 || (size_t)written >= capacity) return -1;
    if (port) *port = (uint16_t)((unsigned)address[2] << 8 | address[3]);
    return 0;
}

int dm_sk_errno(void) {
    dm_lan_sockets *sockets = g_sockets;
    return sockets ? dm_lan_sock_error(sockets) : 50;
}

void dm_sk_set_errno(int error) {
    dm_lan_sock_set_error(g_sockets, error);
    set_guest_errno(error);
}

// NPLN's gRPC transport uses nn::socket::EventFd as its poll wake-up.
// Keep these descriptors below the LAN socket range (128), as the offline
// runtime does, and only serve them in Nextendo mode.
enum {
    NX_EFD_MAX = 64,
    NX_EFD_EBADF = 9,
    NX_EFD_EAGAIN = 35,
    NX_AF_INET = 2,
    NX_AF_INET6 = 28,
    NX_SOCKET_STREAM = 1,
    NX_POLLIN = 1,
    NX_POLLOUT = 4,
    NX_POLLRDNORM = 0x40,
};
typedef struct { int32_t fd; int16_t events, revents; } nx_pollfd;
static struct { uint64_t count; int used, flags; } nx_efd[NX_EFD_MAX];
static pthread_mutex_t nx_efd_lock = PTHREAD_MUTEX_INITIALIZER;

static int nx_efd_used(int fd) {
    return fd >= 0 && fd < NX_EFD_MAX && nx_efd[fd].used;
}
static int nx_efd_create(uint64_t value, int flags) {
    nextendo_serialize_grpc_allocator();
    pthread_mutex_lock(&nx_efd_lock);
    for (int i = 0; i < NX_EFD_MAX; i++) {
        if (!nx_efd[i].used) {
            nx_efd[i].count = value;
            nx_efd[i].used = 1;
            nx_efd[i].flags = flags;
            pthread_mutex_unlock(&nx_efd_lock);
            if (dm_nextendo_trace())
                LOG("[nextendo] EventFd(%llu, %d) -> %d",
                    (unsigned long long)value, flags, i);
            return i;
        }
    }
    pthread_mutex_unlock(&nx_efd_lock);
    return -1;
}
static int nx_efd_read(int fd, uint64_t *out) {
    if (!out || !dm_nextendo_enabled()) return -1;
    pthread_mutex_lock(&nx_efd_lock);
    int result = -1;
    if (!nx_efd_used(fd)) {
        dm_lan_sock_set_error(g_sockets, NX_EFD_EBADF);
    } else if (nx_efd[fd].count) {
        if (nx_efd[fd].flags & 1) {
            *out = 1;
            nx_efd[fd].count--;
        } else {
            *out = nx_efd[fd].count;
            nx_efd[fd].count = 0;
        }
        result = 0;
    } else {
        dm_lan_sock_set_error(g_sockets, NX_EFD_EAGAIN);
    }
    pthread_mutex_unlock(&nx_efd_lock);
    if (dm_nextendo_trace())
        LOG("[nextendo] EventFdRead(%d) -> %d value=%llu",
            fd, result, out ? (unsigned long long)*out : 0);
    return result;
}
static int nx_efd_write(int fd, uint64_t value) {
    if (!dm_nextendo_enabled()) return -1;
    pthread_mutex_lock(&nx_efd_lock);
    int result = -1;
    if (nx_efd_used(fd)) {
        nx_efd[fd].count += value;
        result = 0;
    } else {
        dm_lan_sock_set_error(g_sockets, NX_EFD_EBADF);
    }
    pthread_mutex_unlock(&nx_efd_lock);
    if (dm_nextendo_trace())
        LOG("[nextendo] EventFdWrite(%d, %llu) -> %d",
            fd, (unsigned long long)value, result);
    return result;
}
static int nx_efd_close(int fd) {
    if (!dm_nextendo_enabled() || fd < 0 || fd >= NX_EFD_MAX) return 0;
    pthread_mutex_lock(&nx_efd_lock);
    int used = nx_efd[fd].used;
    if (used) nx_efd[fd].used = 0;
    pthread_mutex_unlock(&nx_efd_lock);
    if (used && dm_nextendo_trace())
        LOG("[nextendo] EventFdClose(%d)", fd);
    return used;
}
static int nx_efd_has(const nx_pollfd *fds, uint64_t count) {
    for (uint64_t i = 0; i < count; i++)
        if (fds[i].fd >= 0 && fds[i].fd < NX_EFD_MAX) return 1;
    return 0;
}
static int nx_efd_mark(nx_pollfd *fds, uint64_t count) {
    int ready = 0;
    pthread_mutex_lock(&nx_efd_lock);
    for (uint64_t i = 0; i < count; i++) {
        int fd = fds[i].fd;
        fds[i].revents = 0;
        if (!nx_efd_used(fd)) continue;
        if (nx_efd[fd].count) {
            if (fds[i].events)
                fds[i].revents |= fds[i].events & (NX_POLLIN | NX_POLLRDNORM);
            else
                fds[i].revents |= NX_POLLIN;
        }
        fds[i].revents |= fds[i].events & NX_POLLOUT;
        if (fds[i].revents) ready++;
    }
    pthread_mutex_unlock(&nx_efd_lock);
    return ready;
}

int dm_sk_poll(void *fds, uint64_t count, int milliseconds) {
    dm_lan_sockets *sockets = lan_sockets();
    if (!dm_nextendo_enabled() || !fds || !nx_efd_has(fds, count))
        return sockets ? dm_lan_sock_poll(sockets, fds, count, milliseconds) : unavailable();
    nx_pollfd *pollfds = fds;
    nx_pollfd *sockets_only = calloc(count ? count : 1, sizeof(*sockets_only));
    int *indexes = calloc(count ? count : 1, sizeof(*indexes));
    if (!sockets_only || !indexes) {
        free(sockets_only);
        free(indexes);
        return unavailable();
    }
    int limit = milliseconds;
    for (int elapsed = 0;; elapsed++) {
        int socket_count = 0;
        for (uint64_t i = 0; i < count; i++) {
            if (pollfds[i].fd >= 128) {
                indexes[socket_count] = (int)i;
                sockets_only[socket_count++] = pollfds[i];
            }
        }
        int ready = nx_efd_mark(pollfds, count);
        if (socket_count) {
            int socket_ready = dm_lan_sock_poll(sockets, sockets_only,
                                                (uint64_t)socket_count, 0);
            if (socket_ready > 0) {
                for (int i = 0; i < socket_count; i++)
                    pollfds[indexes[i]].revents = sockets_only[i].revents;
                ready += socket_ready;
            }
        }
        if (ready || (limit >= 0 && elapsed >= limit)) {
            if (dm_nextendo_trace())
                LOG("[nextendo] EventFdPoll(fd=%d, events=%#x, timeout=%d) -> %d",
                    pollfds[0].fd, pollfds[0].events, milliseconds, ready);
            free(sockets_only);
            free(indexes);
            return ready;
        }
        usleep(1000);
    }
}

int dm_sk_select(int nfds, uint64_t *read_set, uint64_t *write_set, uint64_t *error_set, const int64_t *timeout) {
    dm_lan_sockets *sockets = lan_sockets();
    if (!dm_nextendo_enabled())
        return sockets ? dm_lan_sock_select(sockets, nfds, read_set, write_set, error_set, timeout) : unavailable();
    if (nfds > 1024) nfds = 1024;
    nx_pollfd fds[1024];
    int map[1024];
    int count = 0;
    for (int fd = 0; fd < nfds; fd++) {
        int16_t events = 0;
        if (read_set && (read_set[fd >> 6] >> (fd & 63) & 1)) events |= NX_POLLIN;
        if (write_set && (write_set[fd >> 6] >> (fd & 63) & 1)) events |= NX_POLLOUT;
        if (events) { map[count] = fd; fds[count++] = (nx_pollfd){fd, events, 0}; }
    }
    int64_t ms = timeout ? timeout[0] * 1000 + timeout[1] / 1000 : 100;
    if (ms > INT32_MAX) ms = INT32_MAX;
    int result = dm_sk_poll(fds, (uint64_t)count, (int)ms);
    if (result < 0) return result;
    if (read_set) memset(read_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    if (write_set) memset(write_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    if (error_set) memset(error_set, 0, (size_t)((nfds + 63) / 64) * sizeof(uint64_t));
    int ready = 0;
    for (int i = 0; i < count; i++) {
        int fd = map[i];
        if (fds[i].revents & (NX_POLLIN | NX_POLLRDNORM) && read_set) {
            read_set[fd >> 6] |= 1ull << (fd & 63);
            ready++;
        }
        if (fds[i].revents & NX_POLLOUT && write_set) {
            write_set[fd >> 6] |= 1ull << (fd & 63);
            ready++;
        }
    }
    return ready;
}

HLE_FORCE("_ZN2nn6socket10InitializeERKNS0_6ConfigE", "LAN socket service: initialize", Result,
          h_lan_socket_Initialize, const void *config) {
    (void)config;
    nextendo_serialize_grpc_allocator();
    atomic_store(&g_socket_initialized, 1);
    SOCKET_TRACE("Initialize");
    return socket_network_enabled() ? RES_OK : RES_FAIL;
}
HLE_FORCE("_ZN2nn6socket8internal10InitializeEi", "LAN socket service: initialize internal", Result,
          h_lan_socket_InitializeInternal, int parameter) {
    (void)parameter;
    nextendo_serialize_grpc_allocator();
    atomic_store(&g_socket_initialized, 1);
    SOCKET_TRACE("internal Initialize");
    return socket_network_enabled() ? RES_OK : RES_FAIL;
}
HLE_FORCE("_ZN2nn6socket13IsInitializedEv", "LAN socket service: initialized state", int,
          h_lan_socket_IsInitialized, void) {
    int initialized = socket_network_enabled();
    SOCKET_TRACE("IsInitialized -> %d", initialized);
    return initialized;
}
HLE_FORCE("_ZN2nn6socket10InitializeEPvmmi", "LAN socket service: initialize legacy", Result,
          h_lan_socket_InitializeLegacy, void *memory, uint64_t size, uint64_t allocation, int concurrency) {
    (void)memory;
    (void)size;
    (void)allocation;
    (void)concurrency;
    nextendo_serialize_grpc_allocator();
    atomic_store(&g_socket_initialized, 1);
    SOCKET_TRACE("legacy Initialize");
    return socket_network_enabled() ? RES_OK : RES_FAIL;
}
HLE_FORCE("_ZN2nn6socket8FinalizeEv", "LAN socket service: finalize", Result, h_lan_socket_Finalize, void) {
    pthread_mutex_lock(&g_socket_lock);
    dm_lan_sockets *sockets = g_sockets;
    g_sockets = NULL;
    pthread_mutex_unlock(&g_socket_lock);
    dm_lan_sockets_destroy(sockets);
    atomic_store(&g_socket_initialized, 0);
    return RES_OK;
}

HLE_FORCE("_ZN2nn6socket6SocketENS0_6FamilyENS0_4TypeENS0_8ProtocolE", "LAN socket service: socket", int,
          h_lan_socket_Create, int family, int type, int protocol) {
    dm_lan_sockets *sockets = lan_sockets();
    int host_family = family, host_type = type, host_protocol = protocol;
    if (dm_nextendo_enabled() && family == NX_AF_INET &&
        (type & 0xf) == 3 && protocol == IPPROTO_ICMP) {
        // Pia 7.3 treats the ICMP ping socket as optional. A successful raw
        // socket makes it enter PingJob and later abort on this host, while
        // mkwmp establishes that EPROTONOSUPPORT is the safe Pia path.
        dm_lan_sock_set_error(sockets, 93);
        SOCKET_TRACE("Socket raw ICMP refused for Nextendo Pia ping");
        return guest_result_int(-1);
    }
    if (dm_nextendo_enabled() && family == NX_AF_INET6 &&
        (type == NX_SOCKET_STREAM || type == SOCK_DGRAM)) {
        // gRPC probes IPv6 first. Nextendo's resolver returns the server's
        // IPv4 address, and the established implementation always creates
        // an IPv4 socket regardless of the console's family enum value.
        host_family = NX_AF_INET;
        host_type = type == NX_SOCKET_STREAM ? SOCK_STREAM : SOCK_DGRAM;
        host_protocol = type == NX_SOCKET_STREAM ? IPPROTO_TCP :
                        protocol ? IPPROTO_UDP : 0;
        SOCKET_TRACE("Socket IPv6 probe represented by IPv4 %s",
                     type == NX_SOCKET_STREAM ? "TCP" : "UDP");
    }
    int fd = sockets ? dm_lan_sock_socket(
        sockets, host_family, host_type, host_protocol) : unavailable();
    SOCKET_TRACE("Socket(family=%d, type=%d, protocol=%d) -> %d", family, type, protocol, fd);
    return fd;
}
HLE_FORCE("_ZN2nn6socket6SocketEiii", "LAN socket service: socket legacy", int,
          h_lan_socket_CreateLegacy, int family, int type, int protocol) {
    return h_lan_socket_Create(family, type, protocol);
}
HLE_FORCE("_ZN2nn6socket6detail6SocketENS0_6FamilyENS0_4TypeENS0_8ProtocolE",
          "LAN socket service: detail socket", int,
          h_lan_socket_CreateDetail, int family, int type, int protocol) {
    return h_lan_socket_Create(family, type, protocol);
}
HLE_FORCE("_ZN2nn6socket6detail6SocketEiii", "LAN socket service: detail socket legacy",
          int, h_lan_socket_CreateDetailLegacy, int family, int type, int protocol) {
    return h_lan_socket_Create(family, type, protocol);
}
HLE_FORCE("_ZN2nn6socket4BindEiPK8sockaddrj", "LAN socket service: bind", int,
          h_lan_socket_BindPlain, int fd, const void *address, unsigned size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_bind(sockets, fd, address, size) : unavailable();
    char endpoint[32];
    trace_address(address, size, endpoint, sizeof(endpoint));
    SOCKET_TRACE("Bind(fd=%d, address=%s) -> %d", fd, endpoint, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket4BindEiPKNS0_8SockAddrEj", "LAN socket service: bind typed", int,
          h_lan_socket_Bind, int fd, const void *address, unsigned size) {
    return h_lan_socket_BindPlain(fd, address, size);
}
static int nextendo_connect_redirect(const void *address, unsigned size,
                                     struct sockaddr_in *redirect) {
    if (!dm_nextendo_enabled() || !address || !redirect || size < 8) return 0;
    const uint8_t *bytes = address;
    uint16_t port;
    const uint8_t *ipv4 = NULL;
    if (bytes[1] == AF_INET && size >= sizeof(struct sockaddr_in))
        ipv4 = bytes + 4;
    else if (bytes[1] == AF_INET6 && size >= 24) {
        ipv4 = bytes + 20;
        for (int i = 8; i < 20; i++)
            if (bytes[i]) return 0;
    } else
        return 0;
    if (ipv4[0] || ipv4[1] || ipv4[2] || ipv4[3]) return 0;
    memcpy(&port, bytes + 2, sizeof port);
    if (port != htons(443)) return 0;
    char host[64];
    if (snprintf(host, sizeof host, "%s", dm_nextendo_server_host()) <= 0) return 0;
    memset(redirect, 0, sizeof *redirect);
    redirect->sin_len = sizeof *redirect;
    redirect->sin_family = AF_INET;
    redirect->sin_port = port;
    return inet_pton(AF_INET, host, &redirect->sin_addr) == 1;
}
HLE_FORCE("_ZN2nn6socket7ConnectEiPK8sockaddrj", "LAN socket service: connect", int,
          h_lan_socket_ConnectPlain, int fd, const void *address, unsigned size) {
    dm_lan_sockets *sockets = lan_sockets();
    struct sockaddr_in redirect;
    if (nextendo_connect_redirect(address, size, &redirect)) {
        address = &redirect;
        size = sizeof redirect;
        SOCKET_TRACE("Connect redirected a lost NPLN address to %s",
                     dm_nextendo_server_host());
    }
    int result = sockets ? dm_lan_sock_connect(sockets, fd, address, size) : unavailable();
    if (sockets && dm_nextendo_enabled() && result < 0 && dm_sk_errno() == 11) {
        nx_pollfd ready = {.fd = fd, .events = NX_POLLOUT};
        int error = 0;
        unsigned error_size = sizeof error;
        if (dm_lan_sock_poll(sockets, &ready, 1, 2000) > 0 &&
            dm_lan_sock_getopt(sockets, fd, 0xffff, 0x1007,
                               &error, &error_size) == 0 &&
            error == 0)
            result = 0;
    }
    if (dm_nextendo_enabled()) dm_nextendo_connect_result(result == 0);
    char endpoint[32];
    trace_address(address, size, endpoint, sizeof(endpoint));
    SOCKET_TRACE("Connect(fd=%d, address=%s) -> %d", fd, endpoint, result);
    return guest_result_int(result);
}
HLE_FORCE("_ZN2nn6socket7ConnectEiPKNS0_8SockAddrEj", "LAN socket service: connect typed", int,
          h_lan_socket_Connect, int fd, const void *address, unsigned size) {
    return h_lan_socket_ConnectPlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket6detail7ConnectEiPKNS0_8SockAddrEj",
          "LAN socket service: detail connect typed", int,
          h_lan_socket_ConnectDetail, int fd, const void *address, unsigned size) {
    return h_lan_socket_ConnectPlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket6detail7ConnectEiPK8sockaddrj",
          "LAN socket service: detail connect", int,
          h_lan_socket_ConnectDetailPlain, int fd, const void *address, unsigned size) {
    return h_lan_socket_ConnectPlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket6ListenEii", "LAN socket service: listen", int,
          h_lan_socket_Listen, int fd, int backlog) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_listen(sockets, fd, backlog) : unavailable();
    SOCKET_TRACE("Listen(fd=%d, backlog=%d) -> %d", fd, backlog, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket6AcceptEiP8sockaddrPj", "LAN socket service: accept", int,
          h_lan_socket_AcceptPlain, int fd, void *address, unsigned *size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_accept(sockets, fd, address, size) : unavailable();
    SOCKET_TRACE("Accept(fd=%d) -> %d", fd, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket6AcceptEiPNS0_8SockAddrEPj", "LAN socket service: accept typed", int,
          h_lan_socket_Accept, int fd, void *address, unsigned *size) {
    return h_lan_socket_AcceptPlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket5CloseEi", "LAN socket service: close", int, h_lan_socket_Close, int fd) {
    if (nx_efd_close(fd)) return 0;
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_close(sockets, fd) : unavailable();
    SOCKET_TRACE("Close(fd=%d) -> %d", fd, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket6detail5CloseEi", "LAN socket service: detail close", int,
          h_lan_socket_CloseDetail, int fd) {
    return h_lan_socket_Close(fd);
}
HLE_FORCE("_ZN2nn6socket15DuplicateSocketEim",
          "LAN socket service: duplicate with Switch close semantics", int,
          h_lan_socket_Duplicate, int fd, unsigned flags) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_duplicate(sockets, fd, flags) : unavailable();
    SOCKET_TRACE("DuplicateSocket(fd=%d, flags=%#x) -> %d", fd, flags, result);
    return guest_result_int(result);
}
HLE_FORCE("_ZN2nn6socket6detail15DuplicateSocketEim",
          "LAN socket service: detail duplicate", int,
          h_lan_socket_DuplicateDetail, int fd, unsigned flags) {
    return h_lan_socket_Duplicate(fd, flags);
}
HLE_FORCE("_ZN2nn6socket11GetPeerNameEiP8sockaddrPj", "LAN socket service: peer name", int,
          h_lan_socket_GetPeerNamePlain, int fd, void *address, unsigned *size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_name(sockets, fd, address, size, 1) : unavailable();
    SOCKET_TRACE("GetPeerName(fd=%d) -> %d", fd, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket11GetPeerNameEiPNS0_8SockAddrEPj", "LAN socket service: peer name typed", int,
          h_lan_socket_GetPeerName, int fd, void *address, unsigned *size) {
    return h_lan_socket_GetPeerNamePlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket11GetSockNameEiP8sockaddrPj", "LAN socket service: socket name", int,
          h_lan_socket_GetSockNamePlain, int fd, void *address, unsigned *size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_name(sockets, fd, address, size, 0) : unavailable();
    SOCKET_TRACE("GetSockName(fd=%d) -> %d", fd, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket11GetSockNameEiPNS0_8SockAddrEPj", "LAN socket service: socket name typed", int,
          h_lan_socket_GetSockName, int fd, void *address, unsigned *size) {
    return h_lan_socket_GetSockNamePlain(fd, address, size);
}
HLE_FORCE("_ZN2nn6socket10GetSockOptEiiiPvPj", "LAN socket service: socket option", int,
          h_lan_socket_GetSockOptPlain, int fd, int level, int option, void *value, unsigned *size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_getopt(sockets, fd, level, option, value, size) : unavailable();
    SOCKET_TRACE("GetSockOpt(fd=%d, level=%#x, option=%#x) -> %d", fd, (unsigned)level, (unsigned)option, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket10GetSockOptEiNS0_5LevelENS0_6OptionEPvPj", "LAN socket service: socket option typed", int,
          h_lan_socket_GetSockOpt, int fd, int level, int option, void *value, unsigned *size) {
    return h_lan_socket_GetSockOptPlain(fd, level, option, value, size);
}
HLE_FORCE("_ZN2nn6socket10SetSockOptEiiiPKvj", "LAN socket service: set socket option", int,
          h_lan_socket_SetSockOptPlain, int fd, int level, int option, const void *value, unsigned size) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_setopt(sockets, fd, level, option, value, size) : unavailable();
    SOCKET_TRACE("SetSockOpt(fd=%d, level=%#x, option=%#x, size=%u) -> %d", fd, (unsigned)level, (unsigned)option, size, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket10SetSockOptEiNS0_5LevelENS0_6OptionEPKvj", "LAN socket service: set socket option typed", int,
          h_lan_socket_SetSockOpt, int fd, int level, int option, const void *value, unsigned size) {
    return h_lan_socket_SetSockOptPlain(fd, level, option, value, size);
}
HLE_FORCE("_ZN2nn6socket5FcntlEiiz", "LAN socket service: fcntl", int,
          h_lan_socket_FcntlLegacy, int fd, int command, int value) {
    dm_lan_sockets *sockets = lan_sockets();
    int result = sockets ? dm_lan_sock_fcntl(sockets, fd, command, value) : unavailable();
    SOCKET_TRACE("Fcntl(fd=%d, command=%d, value=%#x) -> %d", fd, command, (unsigned)value, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket5FcntlEiNS0_12FcntlCommandEz", "LAN socket service: fcntl typed", int,
          h_lan_socket_Fcntl, int fd, int command, int value) {
    return h_lan_socket_FcntlLegacy(fd, command, value);
}
static int h_lan_socket_ShutdownLegacy(int fd, int how) {
    dm_lan_sockets *sockets = lan_sockets();
    return sockets ? dm_lan_sock_shutdown(sockets, fd, how) : unavailable();
}
static int h_lan_socket_ShutdownPlain(int fd, int how) {
    return h_lan_socket_ShutdownLegacy(fd, how);
}
__attribute__((used, section("__DATA,swforce")))
static const hle_force_ent hle_force_shutdown_plain =
    {"_ZN2nn6socket8ShutdownEii", (void *)h_lan_socket_ShutdownPlain,
     "LAN socket service: shutdown"};
HLE_FORCE("_ZN2nn6socket8ShutdownEiNS0_14ShutdownMethodE", "LAN socket service: shutdown typed", int,
          h_lan_socket_Shutdown, int fd, int how) {
    return h_lan_socket_ShutdownLegacy(fd, how);
}
HLE_FORCE("_ZN2nn6socket4ReadEiPvm", "LAN socket service: read", long,
          h_lan_socket_Read, int fd, void *data, unsigned long size) {
    dm_lan_sockets *sockets = lan_sockets();
    return guest_result_long(
        sockets ? dm_lan_sock_read(sockets, fd, data, size) : unavailable_long());
}
HLE_FORCE("_ZN2nn6socket5WriteEiPKvm", "LAN socket service: write", long,
          h_lan_socket_Write, int fd, const void *data, unsigned long size) {
    dm_lan_sockets *sockets = lan_sockets();
    return guest_result_long(
        sockets ? dm_lan_sock_write(sockets, fd, data, size) : unavailable_long());
}
HLE_FORCE("_ZN2nn6socket4RecvEiPvmi", "LAN socket service: receive", long,
          h_lan_socket_RecvLegacy, int fd, void *data, unsigned long size, int flags) {
    dm_lan_sockets *sockets = lan_sockets();
    return guest_result_long(
        sockets ? dm_lan_sock_recvfrom(sockets, fd, data, size, flags, NULL, NULL)
                : unavailable_long());
}
HLE_FORCE("_ZN2nn6socket4RecvEiPvmNS0_7MsgFlagE", "LAN socket service: receive typed", long,
          h_lan_socket_Recv, int fd, void *data, unsigned long size, int flags) {
    long result = h_lan_socket_RecvLegacy(fd, data, size, flags);
    if (result >= 0) {
        char bytes[3 * 32 + 1];
        trace_bytes(data, (unsigned long)result, bytes, sizeof(bytes));
        SOCKET_TRACE("Recv(fd=%d, size=%lu) -> %ld bytes=%s", fd, size, result, bytes);
    }
    return result;
}
HLE_FORCE("_ZN2nn6socket4SendEiPKvmi", "LAN socket service: send", long,
          h_lan_socket_SendLegacy, int fd, const void *data, unsigned long size, int flags) {
    dm_lan_sockets *sockets = lan_sockets();
    return guest_result_long(
        sockets ? dm_lan_sock_sendto(sockets, fd, data, size, flags, NULL, 0)
                : unavailable_long());
}
HLE_FORCE("_ZN2nn6socket4SendEiPKvmNS0_7MsgFlagE", "LAN socket service: send typed", long,
          h_lan_socket_Send, int fd, const void *data, unsigned long size, int flags) {
    return h_lan_socket_SendLegacy(fd, data, size, flags);
}
HLE_FORCE("_ZN2nn6socket8RecvFromEiPvmiP8sockaddrPj", "LAN socket service: receive from", long,
          h_lan_socket_RecvFromPlain, int fd, void *data, unsigned long size, int flags, void *address, unsigned *address_size) {
    dm_lan_sockets *sockets = lan_sockets();
    long result = sockets ? dm_lan_sock_recvfrom(sockets, fd, data, size, flags, address, address_size) : unavailable_long();
    if (result >= 0) {
        char endpoint[32], bytes[3 * 32 + 1];
        trace_address(address, address_size ? *address_size : 0, endpoint, sizeof(endpoint));
        trace_bytes(data, (unsigned long)result, bytes, sizeof(bytes));
        SOCKET_TRACE("RecvFrom(fd=%d, size=%lu) -> %ld from=%s bytes=%s", fd, size, result, endpoint, bytes);
    } else if (dm_sk_errno() != 11) {
        SOCKET_TRACE("RecvFrom(fd=%d, size=%lu) -> %ld errno=%d", fd, size, result, dm_sk_errno());
    }
    return guest_result_long(result);
}
HLE_FORCE("_ZN2nn6socket8RecvFromEiPvmNS0_7MsgFlagEPNS0_8SockAddrEPj", "LAN socket service: receive from typed", long,
          h_lan_socket_RecvFrom, int fd, void *data, unsigned long size, int flags, void *address, unsigned *address_size) {
    return h_lan_socket_RecvFromPlain(fd, data, size, flags, address, address_size);
}
HLE_FORCE("_ZN2nn6socket6SendToEiPKvmiPK8sockaddrj", "LAN socket service: send to", long,
          h_lan_socket_SendToPlain, int fd, const void *data, unsigned long size, int flags, const void *address, unsigned address_size) {
    dm_lan_sockets *sockets = lan_sockets();
    long result = sockets ? dm_lan_sock_sendto(sockets, fd, data, size, flags, address, address_size) : unavailable_long();
    char endpoint[32], bytes[3 * 32 + 1];
    trace_address(address, address_size, endpoint, sizeof(endpoint));
    trace_bytes(data, size, bytes, sizeof(bytes));
    SOCKET_TRACE("SendTo(fd=%d, size=%lu, to=%s) -> %ld bytes=%s", fd, size, endpoint, result, bytes);
    return guest_result_long(result);
}
HLE_FORCE("_ZN2nn6socket6SendToEiPKvmNS0_7MsgFlagEPKNS0_8SockAddrEj", "LAN socket service: send to typed", long,
          h_lan_socket_SendTo, int fd, const void *data, unsigned long size, int flags, const void *address, unsigned address_size) {
    return h_lan_socket_SendToPlain(fd, data, size, flags, address, address_size);
}
HLE_FORCE("_ZN2nn6socket4PollEPNS0_6PollFdEmi", "LAN socket service: poll", int,
          h_lan_socket_Poll, void *fds, unsigned long count, int timeout) {
    int result = dm_sk_poll(fds, count, timeout);
    SOCKET_TRACE("Poll(count=%lu, timeout=%d) -> %d", count, timeout, result);
    return result;
}
HLE_FORCE("_ZN2nn6socket4PollEP6pollfdmi", "LAN socket service: poll legacy", int,
          h_lan_socket_PollLegacy, void *fds, unsigned long count, int timeout) {
    return dm_sk_poll(fds, count, timeout);
}
HLE_FORCE("_ZN2nn6socket6detail4PollEPNS0_6PollFdEmi",
          "LAN socket service: detail poll", int,
          h_lan_socket_PollDetail, void *fds, unsigned long count, int timeout) {
    return dm_sk_poll(fds, count, timeout);
}
HLE_FORCE("_ZN2nn6socket6detail4PollEP6pollfdmi", "LAN socket service: detail poll legacy",
          int, h_lan_socket_PollDetailLegacy, void *fds, unsigned long count, int timeout) {
    return dm_sk_poll(fds, count, timeout);
}
HLE_FORCE("poll", "LAN socket service: libc poll", int, h_lan_socket_LibcPoll, void *fds, unsigned long count, int timeout) {
    return dm_sk_poll(fds, count, timeout);
}
HLE_FORCE("_ZN2nn6socket6SelectEiPNS0_5FdSetES2_S2_PNS0_7TimeValE", "LAN socket service: select", int,
          h_lan_socket_Select, int nfds, uint64_t *read_set, uint64_t *write_set, uint64_t *error_set, const int64_t *timeout) {
    return dm_sk_select(nfds, read_set, write_set, error_set, timeout);
}
HLE_FORCE("_ZN2nn6socket6SelectEiP6fd_setS2_S2_P7timeval", "LAN socket service: select legacy", int,
          h_lan_socket_SelectLegacy, int nfds, uint64_t *read_set, uint64_t *write_set, uint64_t *error_set, const int64_t *timeout) {
    return dm_sk_select(nfds, read_set, write_set, error_set, timeout);
}
HLE_FORCE("_ZN2nn6socket6detail6SelectEiPNS0_5FdSetES3_S3_PNS0_7TimeValE",
          "LAN socket service: detail select", int,
          h_lan_socket_SelectDetail, int nfds, uint64_t *read_set,
          uint64_t *write_set, uint64_t *error_set, const int64_t *timeout) {
    return dm_sk_select(nfds, read_set, write_set, error_set, timeout);
}
HLE_FORCE("_ZN2nn6socket6detail6SelectEiP6fd_setS3_S3_P7timeval",
          "LAN socket service: detail select legacy", int,
          h_lan_socket_SelectDetailLegacy, int nfds, uint64_t *read_set,
          uint64_t *write_set, uint64_t *error_set, const int64_t *timeout) {
    return dm_sk_select(nfds, read_set, write_set, error_set, timeout);
}
HLE_FORCE("_ZN2nn6socket12GetLastErrorEv", "LAN socket service: last error", int, h_lan_socket_GetLastError, void) {
    int error = dm_sk_errno();
    SOCKET_TRACE("GetLastError -> %d", error);
    return error;
}
HLE_FORCE("_ZN2nn6socket12GetLastErrnoEv", "LAN socket service: last errno", int, h_lan_socket_GetLastErrno, void) {
    int error = dm_sk_errno();
    SOCKET_TRACE("GetLastErrno -> %d", error);
    return error;
}

HLE_FORCE("nnsocketSocket", "LAN socket service: C socket", int, h_lan_c_Socket, int family, int type, int protocol) {
    return h_lan_socket_Create(family, type, protocol);
}
HLE_FORCE("nnsocketBind", "LAN socket service: C bind", int, h_lan_c_Bind, int fd, const void *address, unsigned size) {
    return h_lan_socket_BindPlain(fd, address, size);
}
HLE_FORCE("nnsocketConnect", "LAN socket service: C connect", int, h_lan_c_Connect, int fd, const void *address, unsigned size) {
    return h_lan_socket_ConnectPlain(fd, address, size);
}
HLE_FORCE("nnsocketListen", "LAN socket service: C listen", int, h_lan_c_Listen, int fd, int backlog) {
    return h_lan_socket_Listen(fd, backlog);
}
HLE_FORCE("nnsocketAccept", "LAN socket service: C accept", int, h_lan_c_Accept, int fd, void *address, unsigned *size) {
    return h_lan_socket_AcceptPlain(fd, address, size);
}
HLE_FORCE("nnsocketClose", "LAN socket service: C close", int, h_lan_c_Close, int fd) {
    return h_lan_socket_Close(fd);
}
HLE_FORCE("nnsocketDuplicateSocket", "LAN socket service: C duplicate", int,
          h_lan_c_Duplicate, int fd, unsigned flags) {
    return h_lan_socket_Duplicate(fd, flags);
}
HLE_FORCE("nnsocketGetPeerName", "LAN socket service: C peer name", int, h_lan_c_GetPeerName, int fd, void *address, unsigned *size) {
    return h_lan_socket_GetPeerNamePlain(fd, address, size);
}
HLE_FORCE("nnsocketGetSockName", "LAN socket service: C socket name", int, h_lan_c_GetSockName, int fd, void *address, unsigned *size) {
    return h_lan_socket_GetSockNamePlain(fd, address, size);
}
HLE_FORCE("nnsocketGetSockOpt", "LAN socket service: C socket option", int, h_lan_c_GetSockOpt,
          int fd, int level, int option, void *value, unsigned *size) {
    return h_lan_socket_GetSockOptPlain(fd, level, option, value, size);
}
HLE_FORCE("nnsocketSetSockOpt", "LAN socket service: C set socket option", int, h_lan_c_SetSockOpt,
          int fd, int level, int option, const void *value, unsigned size) {
    return h_lan_socket_SetSockOptPlain(fd, level, option, value, size);
}
HLE_FORCE("nnsocketFcntl", "LAN socket service: C fcntl", int, h_lan_c_Fcntl, int fd, int command, int value) {
    return h_lan_socket_FcntlLegacy(fd, command, value);
}
HLE_FORCE("nnsocketPoll", "LAN socket service: C poll", int, h_lan_c_Poll, void *fds, unsigned long count, int timeout) {
    return dm_sk_poll(fds, count, timeout);
}
HLE_FORCE("nnsocketRead", "LAN socket service: C read", long, h_lan_c_Read, int fd, void *data, unsigned long size) {
    return h_lan_socket_Read(fd, data, size);
}
HLE_FORCE("nnsocketWrite", "LAN socket service: C write", long, h_lan_c_Write, int fd, const void *data, unsigned long size) {
    return h_lan_socket_Write(fd, data, size);
}
HLE_FORCE("nnsocketRecv", "LAN socket service: C receive", long, h_lan_c_Recv, int fd, void *data, unsigned long size, int flags) {
    return h_lan_socket_RecvLegacy(fd, data, size, flags);
}
HLE_FORCE("nnsocketSend", "LAN socket service: C send", long, h_lan_c_Send, int fd, const void *data, unsigned long size, int flags) {
    return h_lan_socket_SendLegacy(fd, data, size, flags);
}
HLE_FORCE("nnsocketRecvFrom", "LAN socket service: C receive from", long, h_lan_c_RecvFrom,
          int fd, void *data, unsigned long size, int flags, void *address, unsigned *address_size) {
    return h_lan_socket_RecvFromPlain(fd, data, size, flags, address, address_size);
}
HLE_FORCE("nnsocketSendTo", "LAN socket service: C send to", long, h_lan_c_SendTo,
          int fd, const void *data, unsigned long size, int flags, const void *address, unsigned address_size) {
    return h_lan_socket_SendToPlain(fd, data, size, flags, address, address_size);
}
HLE_FORCE("nnsocketRecvMsg", "LAN socket service: receive message", long,
          h_lan_c_RecvMsg, int fd, void *message, int flags) {
    dm_lan_sockets *sockets = lan_sockets();
    long result = sockets ? dm_lan_sock_recvmsg(sockets, fd, message, flags) : unavailable_long();
    if (result >= 0) {
        SOCKET_TRACE("RecvMsg(fd=%d) -> %ld", fd, result);
    } else {
        int error = dm_sk_errno();
        set_guest_errno(error);
        SOCKET_TRACE("RecvMsg(fd=%d) -> %ld errno=%d", fd, result, error);
    }
    return result;
}
HLE_FORCE("nnsocketSendMsg", "LAN socket service: send message", long,
          h_lan_c_SendMsg, int fd, const void *message, int flags) {
    dm_lan_sockets *sockets = lan_sockets();
    long result = sockets ? dm_lan_sock_sendmsg(sockets, fd, message, flags) : unavailable_long();
    SOCKET_TRACE("SendMsg(fd=%d) -> %ld", fd, result);
    return guest_result_long(result);
}
HLE_FORCE("nnsocketGetLastErrno", "LAN socket service: last errno", int, h_lan_c_GetLastErrno, void) {
    int error = dm_sk_errno();
    SOCKET_TRACE("nnsocketGetLastErrno -> %d", error);
    return error;
}
HLE_FORCE("nnsocketSetLastErrno", "LAN socket service: set last errno", void, h_lan_c_SetLastErrno, int error) {
    dm_lan_sock_set_error(g_sockets, error);
    SOCKET_TRACE("nnsocketSetLastErrno(%d)", error);
}
HLE_FORCE("nnsocketGetAddrInfo", "LAN socket service: LAN play does not use DNS", int,
          h_lan_c_GetAddrInfo, const char *host, const char *service, const void *hints, void **result) {
    if (dm_nextendo_enabled()) {
        dm_nextendo_addrinfo *found = NULL;
        int error = dm_nextendo_resolve_addrinfo(
            host, service, hints, &found);
        if (!error && result) *result = found;
        SOCKET_TRACE("GetAddrInfo(%s, %s) -> %d", host ? host : "-",
                     service ? service : "-", error);
        return error;
    }
    if (result) *result = NULL;
    dm_lan_sock_set_error(g_sockets, 50);
    return 4;
}
HLE_FORCE("nnsocketGetAddrInfoWithOptions", "LAN socket service: LAN play does not use DNS", int,
          h_lan_c_GetAddrInfoOptions, const char *host, const char *service, const void *hints,
          void **result, const void *options, unsigned long option_count) {
    (void)options;
    (void)option_count;
    return h_lan_c_GetAddrInfo(host, service, hints, result);
}
HLE_FORCE("nnsocketFreeAddrInfo", "LAN socket service: free address result", void, h_lan_c_FreeAddrInfo, void *result) {
    if (dm_nextendo_enabled()) {
        // NPLN may keep the typed result until after its own completion callback.
        // mkwmp's live implementation also leaves these blocks allocated; freeing
        // here lets the map/string payloads be reused while NPLN still reads them.
        (void)result;
        return;
    }
    (void)result;
}
HLE_FORCE("nnsocketGAIStrError", "LAN socket service: address lookup error", const char *, h_lan_c_GaiStrError, int error) {
    if (dm_nextendo_enabled()) {
        SOCKET_TRACE("GAIStrError(%d)", error);
        return dm_nextendo_gai_strerror(error);
    }
    (void)error;
    return "LAN address lookup is unavailable";
}
HLE_FORCE("nnsocketResolverGetOption", "LAN socket service: resolver options are unavailable", int,
          h_lan_c_ResolverGet, void *option, int key) {
    if (dm_nextendo_enabled()) {
        if (!option) {
            dm_lan_sock_set_error(g_sockets, 22);
            return -1;
        }
        memset((uint8_t *)option + 16, 0, 8);
        return 0;
    }
    (void)option;
    (void)key;
    dm_lan_sock_set_error(g_sockets, 50);
    return -1;
}
HLE_FORCE("nnsocketResolverSetOption", "LAN socket service: resolver options are unavailable", int,
          h_lan_c_ResolverSet, const void *option) {
    if (dm_nextendo_enabled()) return 0;
    (void)option;
    dm_lan_sock_set_error(g_sockets, 50);
    return -1;
}
HLE_FORCE("_ZN2nn6socket11GetAddrInfoEPKcS2_PKNS0_8AddrInfoEPPS3_", "LAN socket service: DNS is unavailable", int,
          h_lan_socket_GetAddrInfo, const char *host, const char *service, const void *hints, void **result) {
    if (dm_nextendo_enabled()) {
        dm_nextendo_addrinfo *found = NULL;
        int error = dm_nextendo_resolve_addrinfo_layout(
            host, service, hints, 1, &found);
        if (!error && result) *result = found;
        SOCKET_TRACE("GetAddrInfo(%s, %s) -> %d", host ? host : "-",
                     service ? service : "-", error);
        return error;
    }
    return h_lan_c_GetAddrInfo(host, service, hints, result);
}
HLE_FORCE("_ZN2nn6socket11GetAddrInfoEPKcS2_PK8addrinfoPPS3_", "LAN socket service: legacy resolver layout", int,
          h_lan_socket_GetAddrInfoLegacy, const char *host, const char *service, const void *hints, void **result) {
    return h_lan_c_GetAddrInfo(host, service, hints, result);
}
HLE_FORCE("_ZN2nn6socket12FreeAddrInfoEPNS0_8AddrInfoE", "LAN socket service: free address result", void,
          h_lan_socket_FreeAddrInfo, void *result) {
    (void)result;
}
HLE_FORCE("_ZN2nn6socket12FreeAddrInfoEP8addrinfo", "LAN socket service: free legacy address result", void,
          h_lan_socket_FreeAddrInfoLegacy, void *result) {
    (void)result;
}
HLE_FORCE("_ZN2nn6socket11GAIStrErrorENS0_7AiErrnoE", "LAN socket service: resolver error text", const char *,
          h_lan_socket_GaiStrErrorLegacy, int error) {
    return h_lan_c_GaiStrError(error);
}

HLE_FORCE("_ZN2nn6socket7EventFdEmNS0_12EventFdFlagsE",
          "Nextendo eventfd for NPLN's poll wake-up", int,
          h_nx_sk_EventFd, unsigned long value, int flags) {
    return dm_nextendo_enabled() ? nx_efd_create(value, flags) : -1;
}
HLE_FORCE("_ZN2nn6socket11EventFdReadEiPm",
          "Nextendo eventfd read", int,
          h_nx_sk_EventFdRead, int fd, unsigned long *value) {
    uint64_t read_value = 0;
    int result = nx_efd_read(fd, &read_value);
    if (!result && value) *value = read_value;
    return result;
}
HLE_FORCE("_ZN2nn6socket12EventFdWriteEim",
          "Nextendo eventfd write", int,
          h_nx_sk_EventFdWrite, int fd, unsigned long value) {
    return nx_efd_write(fd, value);
}
