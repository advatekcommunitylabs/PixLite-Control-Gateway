/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_CUE_STORE_H
#define PIXLITE_CUE_STORE_H
#include "pixlite_commands.h"
#include "pixlite_cues.h"

/* The board resolves targets against a pinned roster. A selector is never
 * the position in the editor. Moving a row cannot change an OSC or radio job.
 * Zero selects no binding. The radio pair denotes a learned device and event. */
enum { PG_KEEP, PG_SET, PG_RELEASE };
typedef struct {
    uint64_t device;
    uint32_t event, id;
    uint16_t targets, fade_ms, level_ms;
    uint8_t playback, loop, level, percent, osc, confirm;
    char name[25], file[PG_MEDIA_NAME_CAPACITY];
    uint8_t reserved[3];
} pg_saved_cue_t;

typedef struct {
    uint32_t version, revision;
    uint16_t roster, count;
    uint8_t reserved[4];
    pg_saved_cue_t items[PG_CUE_LIMIT];
} pg_store_t;

/* Output validation is shared by compact rows and saved cue records. Keep
 * it independent of the cue's name and trigger fields so a dispatch does not
 * need to construct a second, larger record on the receive task's stack. */
static inline bool pg_valid_action_fields(uint32_t id, uint16_t targets, uint16_t roster,
    uint16_t fade_ms, uint16_t level_ms, uint8_t playback, uint8_t loop,
    uint8_t level, uint8_t percent, const char file[PG_MEDIA_NAME_CAPACITY])
{
    if (!id || !targets || (targets & ~roster) ||
        playback > PG_CUE_LIVE || level > PG_RELEASE || (!playback && !level) ||
        loop > 1 || fade_ms > 60000 || (!playback && fade_ms) ||
        level_ms > 60000 || percent > 100 ||
        (level != PG_SET && (percent || level_ms)) ||
        !memchr(file, 0, PG_MEDIA_NAME_CAPACITY)) return false;
    return playback == PG_CUE_FILE ? file[0] != 0 : (!file[0] && !loop);
}

static inline bool pg_valid_record(const pg_saved_cue_t *item, uint16_t roster)
{
    if (!item || item->osc > PG_CUE_LIMIT || (!item->device != !item->event) ||
        item->confirm > 1 || !memchr(item->name, 0, sizeof(item->name)) || !item->name[0] ||
        !pg_valid_action_fields(item->id, item->targets, roster, item->fade_ms, item->level_ms,
            item->playback, item->loop, item->level, item->percent, item->file)) return false;
    for (const unsigned char *p = (const unsigned char *)item->name; *p; ++p)
        if (*p < 32 || *p == 127) return false;
    return true;
}

static inline bool pg_valid_store(const pg_store_t *store)
{
    if (!store || store->version != 1 || !store->revision || !store->roster ||
        store->count > PG_CUE_LIMIT) return false;
    for (unsigned i = 0; i < store->count; ++i) {
        const pg_saved_cue_t *a = &store->items[i];
        if (!pg_valid_record(a, store->roster) || a->id > store->revision) return false;
        for (unsigned j = 0; j < i; ++j) {
            const pg_saved_cue_t *b = &store->items[j];
            if (a->id == b->id || (a->osc && a->osc == b->osc) ||
                (a->device && a->device == b->device && a->event == b->event)) return false;
        }
    }
    return true;
}

static inline const pg_saved_cue_t *pg_resolve(const pg_store_t *store, pg_source_t source,
                                              uint32_t key, uint64_t device)
{
    if (!store || !key || store->count > PG_CUE_LIMIT) return NULL;
    for (unsigned i = 0; i < store->count; ++i) {
        const pg_saved_cue_t *item = &store->items[i];
        switch (source) {
        case PG_OSC: if (key == item->osc) return item; break;
        case PG_ZIGBEE: if (device && device == item->device && key == item->event) return item; break;
        case PG_TOUCH: case PG_WEB: if (key == item->id) return item; break;
        default: return NULL;
        }
    }
    return NULL;
}

/* Prepare an independent draft. The caller owns serialisation, board payload
 * checks and durable commit plus readback before swapping the active store.
 * id=0 creates, NULL replacement deletes. The revision doubles as a monotonic
 * allocator so a removed cue's ID can never address a newly created cue. */
static inline bool pg_prepare_store(const pg_store_t *live, pg_store_t *draft, uint32_t revision,
                                    uint32_t id, const pg_saved_cue_t *replacement)
{
    if (!draft || draft == live || !pg_valid_store(live) || live->revision != revision ||
        revision == UINT32_MAX || (!id && (!replacement || live->count == PG_CUE_LIMIT))) return false;
    unsigned index = 0;
    while (index < live->count && live->items[index].id != id) ++index;
    if (id && index == live->count) return false;
    *draft = *live;
    ++draft->revision;
    if (replacement) {
        draft->items[index] = *replacement;
        draft->items[index].id = id ? id : draft->revision;
        if (!id) ++draft->count;
    } else {
        --draft->count;
        memmove(&draft->items[index], &draft->items[index+1], (draft->count-index)*sizeof(*replacement));
        memset(&draft->items[draft->count], 0, sizeof(*replacement));
    }
    return pg_valid_store(draft);
}

/* A board can keep the saved form in flash and materialise just the selected
 * cue. Do not allocate a 32-cue dispatch book on a receive task's stack. */
static inline bool pg_run_saved(const pg_saved_cue_t *item, uint16_t roster, uint32_t revision,
                                pg_send_fn send, void *context, pg_report_t *report)
{
    if (!pg_valid_record(item, roster)) return false;
    pg_action_t actions[2];
    pg_entry_t entry = { item->id, 0, 0, item->confirm != 0 };
    if (item->playback) {
        const pg_action_t playback = {item->targets, PG_PLAYBACK, item->playback};
        actions[entry.count++] = playback;
    }
    if (item->level) {
        const pg_action_t intensity = {item->targets, PG_INTENSITY, item->level};
        actions[entry.count++] = intensity;
    }
    const pg_book_t book = {revision, &entry, 1, actions, entry.count, roster};
    return pg_dispatch(&book, revision, item->id, send, context, report);
}
#endif
