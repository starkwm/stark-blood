#include <pthread.h>
#include <stdint.h>

static pthread_mutex_t stark_skylight_init_lock = PTHREAD_MUTEX_INITIALIZER;

typedef int32_t (*sls_main_connection_fn)(void);
typedef const void *(*sls_copy_display_spaces_fn)(int32_t);
typedef uint64_t (*sls_get_active_space_fn)(int32_t);
typedef uint64_t (*sls_get_current_space_fn)(int32_t, const void *);
typedef int32_t (*sls_space_get_type_fn)(int32_t, uint64_t);
typedef const void *(*sls_copy_spaces_for_windows_fn)(int32_t, int32_t, const void *);

void stark_skylight_lock(void) {
    pthread_mutex_lock(&stark_skylight_init_lock);
}

void stark_skylight_unlock(void) {
    pthread_mutex_unlock(&stark_skylight_init_lock);
}

int32_t stark_skylight_main_connection(uint64_t fp) {
    return ((sls_main_connection_fn)(uintptr_t)fp)();
}

uint64_t stark_skylight_copy_display_spaces(uint64_t fp, int32_t cid) {
    return (uint64_t)(uintptr_t)((sls_copy_display_spaces_fn)(uintptr_t)fp)(cid);
}

uint64_t stark_skylight_get_active_space(uint64_t fp, int32_t cid) {
    return ((sls_get_active_space_fn)(uintptr_t)fp)(cid);
}

uint64_t stark_skylight_get_current_space(uint64_t fp, int32_t cid, uint64_t display) {
    return ((sls_get_current_space_fn)(uintptr_t)fp)(cid, (const void *)(uintptr_t)display);
}

int32_t stark_skylight_space_get_type(uint64_t fp, int32_t cid, uint64_t space) {
    return ((sls_space_get_type_fn)(uintptr_t)fp)(cid, space);
}

uint64_t stark_skylight_copy_spaces_for_windows(uint64_t fp, int32_t cid, int32_t selector, uint64_t windows) {
    return (uint64_t)(uintptr_t)((sls_copy_spaces_for_windows_fn)(uintptr_t)fp)(cid, selector, (const void *)(uintptr_t)windows);
}
