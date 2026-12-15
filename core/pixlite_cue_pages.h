/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_CUE_PAGES_H
#define PIXLITE_CUE_PAGES_H

#include "pixlite_cue_plan.h"

/* The metadata already owns the first action. Store just the independent
 * overrides for this cue, without allocating a 512-row array in RAM. The
 * enclosing store authenticates the controller roster and cue revision. */
enum { PG_ROW_BYTES = 11 + PG_MEDIA_NAME_CAPACITY - 1,
       PG_PAGE_BYTES = (PG_CUE_TARGETS - 1) * PG_ROW_BYTES };
typedef struct {
    uint32_t offset, checksum;
    uint16_t size, targets, playback;
} pg_page_t;

/* Detect torn writes and damaged records. This is not a credential check. */
static inline uint32_t pg_page_crc(const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = UINT32_MAX;
    while (n--) {
        crc ^= *p++;
        for (unsigned i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
    }
    return ~crc;
}

static inline void pg_put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline uint16_t pg_get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

/* Identical actions share their payload only on disk. Both callers still
 * address each destination by its own stable slot. */
static inline bool pg_same_output(const pg_output_t *a, const pg_output_t *b)
{
    return a->fade_ms == b->fade_ms && a->level_ms == b->level_ms &&
           a->playback == b->playback && a->loop == b->loop &&
           a->level == b->level && a->percent == b->percent && !strcmp(a->file, b->file);
}

static inline bool pg_pack_page(const pg_saved_cue_t *first, uint16_t roster,
                                const pg_output_t *rows, unsigned count, pg_page_t *page,
                                uint8_t *data, size_t capacity)
{
    if (!page || !data || !pg_valid_record(first, roster) ||
        count >= PG_CUE_TARGETS || (count && !rows)) return false;
    pg_page_t meta = {0,0,0,0,0};
    uint16_t at[PG_CUE_TARGETS];
    for (unsigned i = 0; i < count; ++i) {
        const pg_output_t *r = rows + i;
        if (r->id != first->id || !pg_valid_output(r, roster) ||
            (r->targets & (first->targets | meta.targets))) return false;
        meta.targets |= r->targets;
        if (r->playback) meta.playback |= r->targets;
        unsigned j = 0;
        while (j < i && !pg_same_output(r, rows + j)) ++j;
        if (j < i) {
            at[i] = at[j];
            pg_put16(data + at[i], pg_get16(data + at[i]) | r->targets);
            continue;
        }
        const size_t len = strlen(r->file);
        if (meta.size + 11u + len > capacity) return false;
        at[i] = meta.size;
        uint8_t *p = data + meta.size;
        pg_put16(p, r->targets);
        pg_put16(p + 2, r->fade_ms);
        pg_put16(p + 4, r->level_ms);
        p[6] = r->playback;
        p[7] = r->loop;
        p[8] = r->level;
        p[9] = r->percent;
        p[10] = (uint8_t)len;
        memcpy(p + 11, r->file, len);
        meta.size += (uint16_t)(11u + len);
    }
    meta.checksum = pg_page_crc(data, meta.size);
    *page = meta;
    return true;
}

/* Invalidate the output on failure: a valid prefix is never a runnable cue. */
static inline bool pg_unpack_page(const pg_saved_cue_t *first, uint16_t roster,
                                  uint32_t revision, const pg_page_t *page,
                                  const uint8_t *data, size_t size, pg_plan_t *out)
{
    if (!out) return false;
    out->id = out->count = 0;
    if (!data || !page || size != page->size || size > PG_PAGE_BYTES ||
        !pg_valid_record(first, roster) || first->id > revision ||
        pg_page_crc(data, size) != page->checksum) return false;
    uint16_t count = 1, targets = 0, playback = 0;
    out->rows[0] = pg_output(first);
    while (size) {
        if (size < 11 || count >= PG_CUE_TARGETS || data[10] >= PG_MEDIA_NAME_CAPACITY ||
            size < 11u + data[10] || memchr(data + 11, 0, data[10])) return false;
        pg_output_t *r = &out->rows[count++];
        memset(r, 0, sizeof(*r));
        r->id = first->id;
        r->targets = pg_get16(data);
        r->fade_ms = pg_get16(data + 2);
        r->level_ms = pg_get16(data + 4);
        r->playback = data[6];
        r->loop = data[7];
        r->level = data[8];
        r->percent = data[9];
        memcpy(r->file, data + 11, data[10]);
        if (!pg_valid_output(r, roster) || (r->targets & (first->targets | targets))) return false;
        targets |= r->targets;
        if (r->playback) playback |= r->targets;
        size -= 11u + data[10];
        data += 11u + data[10];
    }
    if (targets != page->targets || playback != page->playback) return false;
    out->revision = revision;
    out->roster = roster;
    out->count = count;
    out->id = first->id;
    return true;
}
#endif
