#include <assert.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MALLOC_CAP_SPIRAM = 1024, MALLOC_CAP_8BIT = 4, POOL_BYTES = 96 * 1024 };
static unsigned char storage[POOL_BYTES];
static unsigned calls;
static int fail_allocation = 1;
static jmp_buf refusal;

static void *heap_caps_calloc(size_t count, size_t size, unsigned caps)
{
    ++calls;
    assert(count == 1 && size == POOL_BYTES);
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (fail_allocation) return NULL;
    memset(storage, 0, sizeof(storage));
    return storage;
}
static void fixture_abort(void) { longjmp(refusal, 1); }
#define abort() fixture_abort()
#include "../main/lvgl_pool.h"
#undef abort

int main(void)
{
    if (setjmp(refusal) == 0) {
        (void)advatek_lvgl_pool_alloc(0);
        assert(!"zero-sized pool accepted");
    }
    assert(calls == 0);
    if (setjmp(refusal) == 0) {
        (void)advatek_lvgl_pool_alloc(POOL_BYTES);
        assert(!"PSRAM exhaustion silently accepted");
    }
    assert(calls == 1);
    fail_allocation = 0;
    assert(advatek_lvgl_pool_alloc(POOL_BYTES) == storage && calls == 2);
    storage[0] = 123;
    assert(advatek_lvgl_pool_alloc(POOL_BYTES) == storage && calls == 2 && storage[0] == 123);
    if (setjmp(refusal) == 0) {
        (void)advatek_lvgl_pool_alloc(POOL_BYTES + 8);
        assert(!"changed pool bound accepted");
    }
    assert(calls == 2);
    puts("LVGL pool passed PSRAM-only allocation, no internal fallback, fixed lifetime and changed-size refusal.");
    return 0;
}
