/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_GATEWAY_COMMANDS_H
#define PIXLITE_GATEWAY_COMMANDS_H

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { PG_MEDIA_NAME_CAPACITY = 64, PG_COMMAND_CAPACITY = 512 };

typedef enum {
    PG_CUE_NONE = 0,
    PG_CUE_FILE,
    PG_CUE_BLANK,
    PG_CUE_LIVE
} pg_cue_kind_t;

typedef struct {
    pg_cue_kind_t kind;
    char filename[PG_MEDIA_NAME_CAPACITY];
    bool loop;
} pg_cue_t;

static inline const char *pg_cue_request_name(pg_cue_kind_t kind)
{
    switch (kind) {
    case PG_CUE_FILE:
    case PG_CUE_BLANK: return "modePlayback";
    case PG_CUE_LIVE: return "modeLive";
    default: return NULL;
    }
}

/* Escape a fixed-size controller filename without dynamic allocation. Names
 * are supplied by the commissioned target, and must still be validated by
 * the caller against its current catalogue before dispatch. */
static inline bool pg_escape_filename(const char filename[PG_MEDIA_NAME_CAPACITY],
                                      char escaped[PG_MEDIA_NAME_CAPACITY * 6])
{
    static const char hex[] = "0123456789abcdef";
    size_t length = 0;
    if (!filename[0]) return false;
    for (size_t i = 0; i < PG_MEDIA_NAME_CAPACITY; ++i) {
        const unsigned char c = (unsigned char)filename[i];
        if (c == 0) {
            escaped[length] = 0;
            return true;
        }
        if (c == '\\' || c == '"') {
            escaped[length++] = '\\';
            escaped[length++] = (char)c;
        } else if (c < 32) {
            memcpy(escaped + length, "\\u00", 4);
            length += 4;
            escaped[length++] = hex[c >> 4];
            escaped[length++] = hex[c & 15];
        } else {
            escaped[length++] = (char)c;
        }
    }
    return false;
}

/* A zero length is an unusable request. In that case never expose a partial
 * JSON command to an HTTP caller. API v1.9 uses cnt=0 for indefinite repeat. */
static inline size_t pg_encode_cue_with_fade(const pg_cue_t *cue, uint32_t id,
                                             uint32_t fade_ms, char *output, size_t capacity)
{
    if (!output || !capacity) return 0;
    output[0] = 0;
    if (!cue || !id) return 0;
    char fade[24] = "";
    if (fade_ms) snprintf(fade, sizeof(fade), ",\"fadeMs\":%" PRIu32, fade_ms);
    int n;
    switch (cue->kind) {
    case PG_CUE_FILE: {
        char escaped[PG_MEDIA_NAME_CAPACITY * 6];
        if (!pg_escape_filename(cue->filename, escaped)) return 0;
        n = snprintf(output, capacity,
            "{\"req\":\"modePlayback\",\"id\":%" PRIu32 ",\"params\":{\"op\":\"File\",\"file\":\"%s\",\"cnt\":%d%s}}",
            id, escaped, cue->loop ? 0 : 1, fade);
        break;
    }
    case PG_CUE_BLANK:
        n = snprintf(output, capacity,
            "{\"req\":\"modePlayback\",\"id\":%" PRIu32 ",\"params\":{\"op\":\"Blank\"%s}}", id, fade);
        break;
    case PG_CUE_LIVE:
        // modeCtrl/Stop does not exit continuous playback. Select Live explicitly.
        n = snprintf(output, capacity,
            "{\"req\":\"modeLive\",\"id\":%" PRIu32 ",\"params\":{\"fadeMs\":%" PRIu32 "}}", id, fade_ms);
        break;
    default:
        return 0;
    }
    if (n < 0 || (size_t)n >= capacity) {
        output[0] = 0;
        return 0;
    }
    return (size_t)n;
}

static inline size_t pg_encode_cue(const pg_cue_t *cue, uint32_t id, char *output, size_t capacity)
{
    return pg_encode_cue_with_fade(cue, id, 0, output, capacity);
}

#endif
