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
