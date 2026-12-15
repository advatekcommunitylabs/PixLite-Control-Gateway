#pragma once

#include <stddef.h>
#include <stdlib.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

/* Configuration and UI state are CPU-only. Keep their growth away from the
 * internal DMA heap reserved for display and Ethernet buffers. */
static inline void *panel_memory_allocate(size_t bytes)
{
    if (!bytes || bytes > 256 * 1024) return NULL;
#ifdef ESP_PLATFORM
    return heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return calloc(1, bytes);
#endif
}
