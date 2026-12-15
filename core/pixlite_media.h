#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { PIXLITE_MEDIA_NAME_BYTES = 64 };

static inline bool pixlite_valid_media_name(const char *name)
{
    if (name == NULL) return false;
    size_t length = 0;
    while (length <= (PIXLITE_MEDIA_NAME_BYTES - 1) && name[length] != '\0') ++length;
    if (length < 4 || length > (PIXLITE_MEDIA_NAME_BYTES - 1)) return false;
    const char *suffix = strrchr(name, '.');
    if (suffix == name || suffix == NULL || (strcmp(suffix, ".scn") && strcmp(suffix, ".pl"))) return false;
    for (size_t i = 0; i < length; ++i) {
        const uint8_t first = (uint8_t)name[i];
        if (first < 0x80) {
            if (first < 32 || first == 127 || strchr("\"/\\:*?<>|", first) != NULL) return false;
            continue;
        }
        const size_t count = first >= 0xc2 && first <= 0xdf ? 1 :
            first >= 0xe0 && first <= 0xef ? 2 : first >= 0xf0 && first <= 0xf4 ? 3 : 0;
        if (!count || length - i <= count) return false;
        const uint8_t second = (uint8_t)name[i + 1];
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second > 0x9f) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second > 0x8f)) return false;
        for (size_t j = 0; j < count; ++j) if (((uint8_t)name[++i] & 0xc0) != 0x80) return false;
    }
    return true;
}
