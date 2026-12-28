#include <dlfcn.h>
#include <stdint.h>

typedef int32_t (*stark_ax_get_window_fn)(const void *element, uint32_t *out_id);

/* 1 = unresolved, 0 = unavailable, otherwise resolved function pointer. */
static uintptr_t stark_ax_get_window_cache = 1;

static stark_ax_get_window_fn stark_ax_get_window_ptr(void) {
    uintptr_t cached = __atomic_load_n(&stark_ax_get_window_cache, __ATOMIC_ACQUIRE);
    if (cached == 1) {
        void *sym = dlsym(RTLD_DEFAULT, "_AXUIElementGetWindow");
        cached = (uintptr_t)sym;
        __atomic_store_n(&stark_ax_get_window_cache, cached, __ATOMIC_RELEASE);
    }
    return (stark_ax_get_window_fn)cached;
}

int32_t stark_macos_ax_window_id(const void *element, uint32_t *out_id) {
    if (!element || !out_id) {
        return -1;
    }
    stark_ax_get_window_fn fn = stark_ax_get_window_ptr();
    if (!fn) {
        return -1;
    }
    return fn(element, out_id);
}

int32_t stark_macos_ax_has_window_lookup(void) {
    return stark_ax_get_window_ptr() != (stark_ax_get_window_fn)0 ? 1 : 0;
}

#include <ApplicationServices/ApplicationServices.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>

// Each observer runs on the main loop. Coalesce changes into a single readable
// byte until the caller drains the descriptor and refreshes its snapshot.
struct ax_watch {
    AXObserverRef observer;
    int fds[2];
    bool pending;
};

static void changed(AXObserverRef observer, AXUIElementRef element,
                    CFStringRef notification, void *context) {
    struct ax_watch *watch = context;
    if (watch->pending) return;
    ssize_t n;
    do { n = write(watch->fds[1], "x", 1); } while (n < 0 && errno == EINTR);
    watch->pending = n == 1;
}

void stark_macos_ax_unwatch(struct ax_watch *watch) {
    if (!watch) return;
    if (watch->observer) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(watch->observer),
                              kCFRunLoopCommonModes);
        CFRelease(watch->observer);
    }
    close(watch->fds[0]);
    close(watch->fds[1]);
    free(watch);
}

struct ax_watch *stark_macos_ax_watch(int pid, int *fd) {
    if (pid <= 0 || !pthread_main_np()) return NULL;
    struct ax_watch *watch = calloc(1, sizeof *watch);
    if (!watch) return NULL;
    if (pipe(watch->fds)) { free(watch); return NULL; }
    for (int i = 0; i < 2; i++) {
        if (fcntl(watch->fds[i], F_SETFD, FD_CLOEXEC) ||
            fcntl(watch->fds[i], F_SETFL, O_NONBLOCK)) goto fail;
    }
    if (AXObserverCreate(pid, changed, &watch->observer) != kAXErrorSuccess) goto fail;
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    if (!app) goto fail;
    AXUIElementSetMessagingTimeout(app, 0.25f);
    CFStringRef names[] = {
        kAXWindowCreatedNotification, kAXUIElementDestroyedNotification,
        kAXFocusedWindowChangedNotification, kAXWindowMiniaturizedNotification,
        kAXWindowDeminiaturizedNotification, kAXTitleChangedNotification,
        kAXMovedNotification, kAXResizedNotification
    };
    bool registered = false;
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        AXError err = AXObserverAddNotification(watch->observer, app, names[i], watch);
        if (err == kAXErrorSuccess) registered = true;
        if (err == kAXErrorCannotComplete || err == kAXErrorAPIDisabled) break;
    }
    CFRelease(app);
    if (!registered) goto fail;
    CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(watch->observer),
                       kCFRunLoopCommonModes);
    *fd = watch->fds[0];
    return watch;
fail:
    stark_macos_ax_unwatch(watch);
    return NULL;
}

int stark_macos_ax_drain(struct ax_watch *watch) {
    if (!watch || !watch->pending) return 0;
    char byte;
    ssize_t n;
    do { n = read(watch->fds[0], &byte, 1); } while (n < 0 && errno == EINTR);
    watch->pending = false;
    return n == 1;
}
