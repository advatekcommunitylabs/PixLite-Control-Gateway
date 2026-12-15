#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define ESP_PLATFORM 1
enum {MALLOC_CAP_SPIRAM = 1024, MALLOC_CAP_8BIT = 4};
static unsigned char data[128];
static unsigned calls;
static int unavailable;
static void *heap_caps_calloc(size_t count, size_t bytes, unsigned caps)
{
    ++calls;
    assert(count == 1 && bytes == sizeof(data));
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (unavailable) return NULL;
    memset(data, 0, sizeof(data));
    return data;
}
#include "../main/panel_memory.h"
int main(void)
{
    assert(!panel_memory_allocate(0) && !panel_memory_allocate(256 * 1024 + 1) && !calls);
    unavailable = 1;
    assert(!panel_memory_allocate(sizeof(data)) && calls == 1);
    unavailable = 0;
    memset(data, 123, sizeof(data));
    assert(panel_memory_allocate(sizeof(data)) == data && calls == 2);
    for (size_t i = 0; i < sizeof(data); ++i) assert(data[i] == 0);
    puts("Configuration memory passed PSRAM-only allocation, bounded size, zero initialization and no internal fallback.");
}
