#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef uint32_t ID;
typedef int32_t CID;
typedef void (*Notify)(ID, const void *, intptr_t, void *);
typedef void (*ConnectionNotify)(ID, const void *, intptr_t, void *, CID);

// The private setter ABI includes void returns. Never inspect their return registers.
#define REQUIRED(X) \
    X(CID, SLSMainConnectionID, (void)) \
    X(int, SLSGetWindowBounds, (CID, ID, CGRect *)) \
    X(int, SLSGetWindowSubLevel, (CID, ID)) \
    X(int, SLSGetWindowOwner, (CID, ID, CID *)) \
    X(int, SLSConnectionGetPID, (CID, pid_t *)) \
    X(int, SLSWindowIsOrderedIn, (CID, ID, bool *)) \
    X(CFArrayRef, SLSCopyWindowsWithOptionsAndTags, (CID, ID, CFArrayRef, ID, uint64_t *, uint64_t *)) \
    X(CFTypeRef, SLSWindowQueryWindows, (CID, CFArrayRef, ID)) \
    X(CFTypeRef, SLSWindowQueryResultCopyWindows, (CFTypeRef)) \
    X(bool, SLSWindowIteratorAdvance, (CFTypeRef)) \
    X(ID, SLSWindowIteratorGetWindowID, (CFTypeRef)) \
    X(ID, SLSWindowIteratorGetParentID, (CFTypeRef)) \
    X(uint64_t, SLSWindowIteratorGetTags, (CFTypeRef)) \
    X(uint64_t, SLSWindowIteratorGetAttributes, (CFTypeRef)) \
    X(int, SLSWindowIteratorGetLevel, (CFTypeRef)) \
    X(int, SLSRegisterNotifyProc, (Notify, ID, void *)) \
    X(int, SLSRemoveNotifyProc, (Notify, ID, void *)) \
    X(int, SLSRegisterConnectionNotifyProc, (CID, ConnectionNotify, ID, void *)) \
    X(int, SLSRemoveConnectionNotifyProc, (CID, ConnectionNotify, ID, void *)) \
    X(int, SLSGetEventPort, (CID, mach_port_t *)) \
    X(CFTypeRef, SLEventCreateNextEvent, (CID)) \
    X(int, SLSRequestNotificationsForWindows, (CID, const ID *, int)) \
    X(int, CGSNewRegionWithRect, (const CGRect *, CFTypeRef *)) \
    X(int, SLSNewWindow, (CID, int, float, float, CFTypeRef, ID *)) \
    X(void, SLSReleaseWindow, (CID, ID)) \
    X(void, SLSSetWindowShape, (CID, ID, float, float, CFTypeRef)) \
    X(void, SLSSetWindowResolution, (CID, ID, double)) \
    X(void, SLSSetWindowOpacity, (CID, ID, bool)) \
    X(void, SLSSetWindowTags, (CID, ID, const uint64_t *, int)) \
    X(void, SLSClearWindowTags, (CID, ID, const uint64_t *, int)) \
    X(void, SLSWindowSetShadowProperties, (ID, CFDictionaryRef)) \
    X(CGContextRef, SLWindowContextCreate, (CID, ID, CFDictionaryRef)) \
    X(void, SLSFlushWindowContentRegion, (CID, ID, const void *)) \
    X(CFTypeRef, SLSTransactionCreate, (CID)) \
    X(void, SLSTransactionMoveWindowWithGroup, (CFTypeRef, ID, CGPoint)) \
    X(void, SLSTransactionSetWindowLevel, (CFTypeRef, ID, int)) \
    X(void, SLSTransactionSetWindowSubLevel, (CFTypeRef, ID, int)) \
    X(void, SLSTransactionOrderWindow, (CFTypeRef, ID, int, ID)) \
    X(void, SLSTransactionCommit, (CFTypeRef, int)) \
    X(void, SLSAddWindowsToSpaces, (CID, CFArrayRef, CFArrayRef)) \
    X(void, SLSRemoveWindowsFromSpaces, (CID, CFArrayRef, CFArrayRef))

#define DECLARE(result, name, args) static result (*name) args;
REQUIRED(DECLARE)
static CFArrayRef (*SLSWindowIteratorGetCornerRadii)(CFTypeRef);
static CID cid;
static pthread_once_t once = PTHREAD_ONCE_INIT;

static void load(void) {
    // Deliberately keep the library loaded through callback teardown.
    void *lib = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
#define RESOLVE(result, name, args) if (!(name = dlsym(lib, #name))) return;
    REQUIRED(RESOLVE)
    SLSWindowIteratorGetCornerRadii = dlsym(lib, "SLSWindowIteratorGetCornerRadii");
    cid = SLSMainConnectionID();
}

static bool ready(void) {
    pthread_once(&once, load);
    return cid != 0;
}

static CFArrayRef numbers(const uint64_t *values, size_t count) {
    CFMutableArrayRef array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    if (!array) return NULL;
    for (size_t i = 0; i < count; ++i) {
        CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt64Type, values + i);
        if (!number) { CFRelease(array); return NULL; }
        CFArrayAppendValue(array, number);
        CFRelease(number);
    }
    return array;
}

CFTypeRef stark_wm_query(ID id, const uint64_t *spaces, size_t count) {
    if (!ready()) return NULL;
    uint64_t value = id, set = 0, clear = 0;
    CFArrayRef ids;
    if (id) {
        ids = numbers(&value, 1);
    } else {
        CFArrayRef list = numbers(spaces, count);
        if (!list) return NULL;
        ids = SLSCopyWindowsWithOptionsAndTags(cid, 0, list, 7, &set, &clear);
        CFRelease(list);
    }
    if (!ids) return NULL;
    CFTypeRef query = SLSWindowQueryWindows(cid, ids, 0);
    CFRelease(ids);
    if (!query) return NULL;
    CFTypeRef iter = SLSWindowQueryResultCopyWindows(query);
    CFRelease(query);
    return iter;
}

void stark_wm_end(CFTypeRef iter) { CFRelease(iter); }

int stark_wm_owner(ID id, CID *owner) {
    return ready() && !SLSGetWindowOwner(cid, id, owner) && *owner;
}

int stark_wm_pid(CID owner, pid_t *pid) {
    return ready() && !SLSConnectionGetPID(owner, pid);
}

int stark_wm_bounds(ID id, CGRect *r) {
    return ready() && !SLSGetWindowBounds(cid, id, r) &&
        isfinite(r->origin.x) && isfinite(r->origin.y) &&
        isfinite(r->size.width) && isfinite(r->size.height) &&
        r->size.width > 0 && r->size.height > 0;
}

typedef struct {
    CGRect frame;
    uint64_t tags, attributes;
    double radius;
    ID id, parent;
    int owner, pid, level, sublevel, ordered;
} Row;

int stark_wm_next(CFTypeRef iter, Row *row) {
    while (SLSWindowIteratorAdvance(iter)) {
        ID id = SLSWindowIteratorGetWindowID(iter);
        bool ordered = false;
        if (!stark_wm_owner(id, &row->owner) || !stark_wm_pid(row->owner, &row->pid) ||
            !stark_wm_bounds(id, &row->frame) || SLSWindowIsOrderedIn(cid, id, &ordered)) continue;
        row->id = id;
        row->ordered = ordered;
        row->parent = SLSWindowIteratorGetParentID(iter);
        row->tags = SLSWindowIteratorGetTags(iter);
        row->attributes = SLSWindowIteratorGetAttributes(iter);
        row->level = SLSWindowIteratorGetLevel(iter);
        row->sublevel = SLSGetWindowSubLevel(cid, id);
        double radius = 0;
        CFArrayRef radii = SLSWindowIteratorGetCornerRadii ? SLSWindowIteratorGetCornerRadii(iter) : NULL;
        if (radii) {
            if (CFGetTypeID(radii) == CFArrayGetTypeID() && CFArrayGetCount(radii)) {
                CFTypeRef first = CFArrayGetValueAtIndex(radii, 0);
                if (CFGetTypeID(first) == CFNumberGetTypeID())
                    CFNumberGetValue(first, kCFNumberDoubleType, &radius);
            }
            CFRelease(radii);
        }
        row->radius = isfinite(radius) && radius > 0 ? radius : 9;
        return 1;
    }
    return 0;
}

int stark_wm_subscribe(const ID *ids, size_t count) {
    return ready() && count <= INT32_MAX && !SLSRequestNotificationsForWindows(cid, count ? ids : NULL, count);
}

// Only start/stop run on the main thread. The lock protects against late writes
// to a closed (possibly recycled) descriptor, even after a subsequent start.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int reader = -1, writer = -1;
static uintptr_t epoch;
static bool overflow;
static const ID codes[] = {723,804,806,807,808,811,815,816,1322,1325,1326,1401,1508};
static size_t registered;
static bool connected;
static CFMachPortRef event_port;
static CFRunLoopSourceRef event_source;
typedef struct { ID code, window; } Packet;

static void notify(ID code, const void *bytes, intptr_t count, void *token) {
    Packet event = {code, 0};
    if (code != 1204 && code != 1401 && code != 1508) {
        int offset = (code == 1325 || code == 1326) ? 8 : 0;
        if (!bytes || count < offset + 4) return;
        memcpy(&event.window, (const uint8_t *)bytes + offset, 4);
        if (!event.window) return;
    }
    pthread_mutex_lock(&lock);
    if (writer >= 0 && (uintptr_t)token == epoch) {
        ssize_t n;
        do { n = write(writer, &event, sizeof event); } while (n < 0 && errno == EINTR);
        if (n != sizeof event) overflow = true;
    }
    pthread_mutex_unlock(&lock);
}

static void connection_notify(ID code, const void *bytes, intptr_t count, void *token, CID connection) {
    (void)connection;
    notify(code, bytes, count, token);
}

// SkyLight only calls notify procs while its connection's event queue is drained. AppKit's event loop
// does that; a plain CFRunLoop does not, so drain the queue whenever its port has a message.
static void drain(CFMachPortRef port, void *message, CFIndex size, void *info) {
    (void)port; (void)message; (void)size; (void)info;
    CFTypeRef event;
    while ((event = SLEventCreateNextEvent(cid))) CFRelease(event);
}

static bool watch_events(void) {
    mach_port_t port = MACH_PORT_NULL;
    if (SLSGetEventPort(cid, &port) || port == MACH_PORT_NULL) return false;
    event_port = CFMachPortCreateWithPort(NULL, port, drain, NULL, NULL);
    if (!event_port) return false;
    event_source = CFMachPortCreateRunLoopSource(NULL, event_port, 0);
    if (!event_source) return false;
    CFRunLoopAddSource(CFRunLoopGetMain(), event_source, kCFRunLoopDefaultMode);
    return true;
}

static void unwatch_events(void) {
    if (event_source) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), event_source, kCFRunLoopDefaultMode);
        CFRelease(event_source);
        event_source = NULL;
    }
    if (event_port) {
        CFRelease(event_port);
        event_port = NULL;
    }
}

void stark_wm_stop(void) {
    if (reader < 0) return;
    unwatch_events();
    pthread_mutex_lock(&lock);
    close(writer);
    close(reader);
    reader = writer = -1;
    overflow = false;
    pthread_mutex_unlock(&lock);
    if (connected) SLSRemoveConnectionNotifyProc(cid, connection_notify, 1204, (void *)epoch);
    connected = false;
    while (registered) SLSRemoveNotifyProc(notify, codes[--registered], (void *)epoch);
}

int stark_wm_start(void) {
    int ends[2];
    if (!ready() || reader >= 0 || pipe(ends)) return 0;
    for (int i = 0; i < 2; ++i) {
        if (fcntl(ends[i], F_SETFD, FD_CLOEXEC) || fcntl(ends[i], F_SETFL, O_NONBLOCK)) {
            close(ends[0]);
            close(ends[1]);
            return 0;
        }
    }
    pthread_mutex_lock(&lock);
    reader = ends[0];
    writer = ends[1];
    ++epoch;
    pthread_mutex_unlock(&lock);
    for (; registered < sizeof codes / sizeof codes[0]; ++registered) {
        if (SLSRegisterNotifyProc(notify, codes[registered], (void *)epoch)) goto fail;
    }
    if (SLSRegisterConnectionNotifyProc(cid, connection_notify, 1204, (void *)epoch)) goto fail;
    connected = true;
    if (!watch_events()) goto fail;
    return 1;
fail:
    stark_wm_stop();
    return 0;
}

int stark_wm_fd(void) { return reader; }

int stark_wm_read(Packet *event) {
    if (reader < 0) return 0;
    ssize_t n;
    do { n = read(reader, event, sizeof *event); } while (n < 0 && errno == EINTR);
    if (n == sizeof *event) return 1;
    pthread_mutex_lock(&lock);
    bool lost = overflow;
    overflow = false;
    pthread_mutex_unlock(&lock);
    if (lost) *event = (Packet){0, 0}; // Request a full refresh after overflow.
    return lost;
}

static CFTypeRef region(double w, double h) {
    CGRect r = CGRectMake(0, 0, w, h);
    CFTypeRef result = NULL;
    if (CGSNewRegionWithRect(&r, &result)) {
        if (result) CFRelease(result);
        return NULL;
    }
    return result;
}

ID stark_wm_create(double w, double h) {
    if (!ready()) return 0;
    CFTypeRef shape = region(w, h);
    if (!shape) return 0;
    ID id = 0;
    int error = SLSNewWindow(cid, 2, -10000, -10000, shape, &id);
    CFRelease(shape);
    return error ? 0 : id;
}

int stark_wm_shape(ID id, double x, double y, double w, double h) {
    CFTypeRef shape = region(w, h);
    if (!shape) return 0;
    SLSSetWindowShape(cid, id, x, y, shape);
    CFRelease(shape);
    return 1;
}

void stark_wm_resolution(ID id, double scale) { SLSSetWindowResolution(cid, id, scale); }
void stark_wm_opacity(ID id, int opaque) { SLSSetWindowOpacity(cid, id, opaque != 0); }
void stark_wm_tags(ID id, uint64_t set, uint64_t clear) {
    if (set) SLSSetWindowTags(cid, id, &set, 64);
    if (clear) SLSClearWindowTags(cid, id, &clear, 64);
}

int stark_wm_shadow(ID id, double density) {
    CFNumberRef value = CFNumberCreate(NULL, kCFNumberDoubleType, &density);
    if (!value) return 0;
    const void *keys[] = {CFSTR("com.apple.WindowShadowDensity")}, *values[] = {value};
    CFDictionaryRef dict = CFDictionaryCreate(NULL, keys, values, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(value);
    if (!dict) return 0;
    SLSWindowSetShadowProperties(id, dict);
    CFRelease(dict);
    return 1;
}

int stark_wm_spaces(ID id, const uint64_t *spaces, size_t count, int add) {
    uint64_t value = id;
    CFArrayRef windows = numbers(&value, 1);
    if (!windows) return 0;
    CFArrayRef list = numbers(spaces, count);
    if (list) {
        if (add) SLSAddWindowsToSpaces(cid, windows, list);
        else SLSRemoveWindowsFromSpaces(cid, windows, list);
        CFRelease(list);
    }
    CFRelease(windows);
    return list != NULL;
}

CGContextRef stark_wm_context(ID id) { return SLWindowContextCreate(cid, id, NULL); }
void stark_wm_flush(ID id) { SLSFlushWindowContentRegion(cid, id, NULL); }
void stark_wm_release(ID id) { SLSReleaseWindow(cid, id); }

CFTypeRef stark_wm_transaction(void) { return ready() ? SLSTransactionCreate(cid) : NULL; }
void stark_wm_move(CFTypeRef t, ID id, double x, double y) {
    SLSTransactionMoveWindowWithGroup(t, id, CGPointMake(x, y));
}
void stark_wm_level(CFTypeRef t, ID id, int level) { SLSTransactionSetWindowLevel(t, id, level); }
void stark_wm_sublevel(CFTypeRef t, ID id, int level) { SLSTransactionSetWindowSubLevel(t, id, level); }
void stark_wm_order(CFTypeRef t, ID id, int order, ID relative) {
    SLSTransactionOrderWindow(t, id, order, relative);
}
void stark_wm_commit(CFTypeRef t) {
    SLSTransactionCommit(t, 0);
    CFRelease(t);
}
