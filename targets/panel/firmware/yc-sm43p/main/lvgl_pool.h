#ifndef ADVATEK_LVGL_POOL_H
#define ADVATEK_LVGL_POOL_H

#include <stddef.h>
#include <stdlib.h>
#include "esp_heap_caps.h"

/* LVGL's fixed TLSF pool holds CPU-only objects. Keep its configured bound while
 * leaving internal DMA memory for the board's unchanged RGB bounce buffers.
 * The pool has application lifetime, matching LVGL's original static array. */
static inline void *advatek_lvgl_pool_alloc(size_t bytes)
{
    static void *pool;
    static size_t pool_bytes;
    if (bytes == 0 || (pool != NULL && bytes != pool_bytes)) abort();
    if (pool == NULL) {
        pool = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (pool == NULL) abort();
        pool_bytes = bytes;
    }
    return pool;
}

#endif
