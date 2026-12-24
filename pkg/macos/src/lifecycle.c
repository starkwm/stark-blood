#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>

// Use AppKit's exported names, including notifications with no application in userInfo.
extern id const NSWorkspaceDidHideApplicationNotification, NSWorkspaceDidUnhideApplicationNotification,
    NSWorkspaceActiveSpaceDidChangeNotification, NSWorkspaceWillSleepNotification,
    NSWorkspaceDidWakeNotification, NSWorkspaceSessionDidBecomeActiveNotification,
    NSWorkspaceSessionDidResignActiveNotification, NSWorkspaceApplicationKey;

static id send(id obj, const char *name) {
    return ((id (*)(id, SEL))objc_msgSend)(obj, sel_registerName(name));
}

static id center, tokens[7];
static int ends[2] = {-1, -1};
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uintptr_t generation;

// Only the main thread manages observers. A late callback holds just a generation number.
static void post(uintptr_t epoch, int kind, int pid) {
    int32_t packet[] = {kind, pid};
    pthread_mutex_lock(&lock);
    if (epoch == generation && ends[1] >= 0) {
        while (write(ends[1], packet, sizeof packet) < 0 && errno == EINTR) {}
    }
    pthread_mutex_unlock(&lock);
}

static void display(CGDirectDisplayID id, CGDisplayChangeSummaryFlags flags, void *context) {
    if (!(flags & kCGDisplayBeginConfigurationFlag)) post((uintptr_t)context, 7, 0);
}

static void cleanup(void) {
    pthread_mutex_lock(&lock);
    generation++;
    close(ends[0]);
    close(ends[1]);
    ends[0] = ends[1] = -1;
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < 7; ++i) {
        if (!tokens[i]) continue;
        ((void (*)(id, SEL, id))objc_msgSend)(center, sel_registerName("removeObserver:"), tokens[i]);
        tokens[i] = nil;
    }
}

void stark_macos_lifecycle_stop(void) {
    CGDisplayRemoveReconfigurationCallback(display, (void *)generation);
    cleanup();
}

int stark_macos_lifecycle_start(void) {
    int fds[2];
    if (ends[0] >= 0 || pipe(fds)) return -1;
    for (int i = 0; i < 2; ++i) {
        if (fcntl(fds[i], F_SETFD, FD_CLOEXEC) || fcntl(fds[i], F_SETFL, O_NONBLOCK)) {
            close(fds[0]);
            close(fds[1]);
            return -1;
        }
    }
    pthread_mutex_lock(&lock);
    ends[0] = fds[0];
    ends[1] = fds[1];
    uintptr_t epoch = ++generation;
    pthread_mutex_unlock(&lock);
    center = send(send((id)objc_getClass("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
    id names[] = {NSWorkspaceDidHideApplicationNotification, NSWorkspaceDidUnhideApplicationNotification,
        NSWorkspaceActiveSpaceDidChangeNotification, NSWorkspaceWillSleepNotification,
        NSWorkspaceDidWakeNotification, NSWorkspaceSessionDidBecomeActiveNotification,
        NSWorkspaceSessionDidResignActiveNotification};
    SEL add = sel_registerName("addObserverForName:object:queue:usingBlock:");
    for (int i = 0; i < 7; ++i) {
        void (^handler)(id) = ^(id note) {
            int pid = 0;
            if (i < 2) {
                id app = ((id (*)(id, SEL, id))objc_msgSend)(send(note, "userInfo"),
                    sel_registerName("objectForKey:"), NSWorkspaceApplicationKey);
                pid = ((int (*)(id, SEL))objc_msgSend)(app, sel_registerName("processIdentifier"));
            }
            post(epoch, i, pid);
        };
        tokens[i] = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
            center, add, names[i], nil, nil, handler);
        if (!tokens[i]) { cleanup(); return -1; }
    }
    if (CGDisplayRegisterReconfigurationCallback(display, (void *)epoch)) {
        cleanup();
        return -1;
    }
    return ends[0];
}

int stark_macos_lifecycle_read(int32_t *pid) {
    int32_t packet[2];
    ssize_t n;
    do { n = read(ends[0], packet, sizeof packet); } while (n < 0 && errno == EINTR);
    if (n != sizeof packet) return -1;
    *pid = packet[1];
    return packet[0];
}
