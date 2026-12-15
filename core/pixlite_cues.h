/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_GATEWAY_CUES_H
#define PIXLITE_GATEWAY_CUES_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* Stable IDs refer to entries in one immutable configuration revision.
 * A tile, OSC address or gesture can move without changing its cue. */
enum { PG_CUE_LIMIT = 32, PG_CUE_TARGETS = 16 };
typedef enum { PG_TOUCH, PG_OSC, PG_ZIGBEE, PG_WEB } pg_source_t;
typedef enum { PG_IGNORE, PG_PROMPT, PG_RUN } pg_decision_t;
typedef enum { PG_UNSENT, PG_BLOCKED, PG_REJECTED, PG_UNCERTAIN, PG_ACCEPTED, PG_CONFIRMED } pg_result_t;
typedef enum { PG_PLAYBACK, PG_INTENSITY } pg_step_t;

typedef struct {
    uint32_t id;
    uint16_t first, count;
    bool confirm_touch;
} pg_entry_t;

typedef struct {
    uint16_t targets; /* Resolved against this revision's verified MAC roster. */
    pg_step_t step;
    uint16_t payload; /* Index into the adapter's validated action data. */
} pg_action_t;

typedef struct {
    uint32_t revision;
    const pg_entry_t *entries;
    size_t count;
    const pg_action_t *actions;
    size_t length;
    uint16_t roster;
} pg_book_t;

typedef struct {
    pg_result_t playback[PG_CUE_TARGETS], intensity[PG_CUE_TARGETS];
} pg_report_t;

static inline pg_decision_t pg_decide(pg_source_t source, bool locked, bool confirm_touch, bool learning)
{
    /* The receiver marks only the input being learned. Other sources stay live. */
    if (learning) return PG_IGNORE;
    switch (source) {
    case PG_TOUCH: return locked ? PG_IGNORE : confirm_touch ? PG_PROMPT : PG_RUN;
    case PG_WEB: case PG_OSC: case PG_ZIGBEE: return PG_RUN;
    default: return PG_IGNORE;
    }
}

static inline bool pg_can_adjust(bool has_playback, pg_result_t playback)
{
    /* Acknowledgement alone does not tell us which mode is now active. */
    return !has_playback || playback == PG_CONFIRMED;
}

static inline const pg_entry_t *pg_lookup(const pg_book_t *book, uint32_t id)
{
    if (!book || !book->entries || book->count > PG_CUE_LIMIT || !id) return NULL;
    const pg_entry_t *found = NULL;
    for (size_t i = 0; i < book->count; i++) {
        if (book->entries[i].id != id) continue;
        if (found) return NULL;
        found = &book->entries[i];
    }
    return found;
}

/* Validate the whole draft before replacing a live configuration. A controller
 * reached directly and via a group must not receive two playback commands. */
static inline bool pg_validate_book(const pg_book_t *book, uint16_t *conflict)
{
    if (conflict) *conflict = 0;
    if (!book || !book->revision || book->count > PG_CUE_LIMIT ||
        (book->count && (!book->entries || !book->actions))) return false;
    for (size_t i = 0; i < book->count; i++) {
        const pg_entry_t *entry = &book->entries[i];
        if (!pg_lookup(book, entry->id) || !entry->count || entry->first > book->length ||
            entry->count > book->length - entry->first) return false;
        uint16_t seen[2] = {0, 0};
        for (size_t n = 0; n < entry->count; n++) {
            const pg_action_t *a = &book->actions[entry->first + n];
            if (!a->targets || (a->targets & ~book->roster) ||
                (a->step != PG_PLAYBACK && a->step != PG_INTENSITY)) return false;
            const uint16_t duplicate = (uint16_t)(seen[a->step] & a->targets);
            if (duplicate) {
                if (conflict) *conflict = duplicate;
                return false;
            }
            seen[a->step] |= a->targets;
        }
    }
    return true;
}

/* Adapter must recheck revision, authority, deadline, identity and payload
 * before each write. It owns the connection. Never retry an ambiguous write. */
typedef pg_result_t (*pg_send_fn)(void *context, uint32_t revision, unsigned target, const pg_action_t *action);
static inline void pg_run_resolved(const pg_action_t *actions, size_t count, uint32_t revision,
                                   pg_send_fn send, void *context, pg_report_t *report)
{
    if (!send || !report || !actions || !revision) return;
    /* The panel also calls this directly with an already resolved group. */
    for (size_t i = 0; i < count; ++i)
        if (actions[i].step != PG_PLAYBACK && actions[i].step != PG_INTENSITY) return;
    for (unsigned target = 0; target < PG_CUE_TARGETS; target++) {
        const pg_action_t *steps[2] = {NULL, NULL};
        for (size_t i = 0; i < count; i++) {
            const pg_action_t *action = &actions[i];
            if (action->targets & (1u << target)) steps[action->step] = action;
        }
        report->playback[target] = steps[0] ? send(context, revision, target, steps[0]) : PG_UNSENT;
        report->intensity[target] = PG_UNSENT;
        if (steps[1]) {
            report->intensity[target] = pg_can_adjust(steps[0] != NULL, report->playback[target])
                ? send(context, revision, target, steps[1]) : PG_BLOCKED;
        }
    }
}

static inline bool pg_dispatch(const pg_book_t *book, uint32_t revision, uint32_t id,
                               pg_send_fn send, void *context, pg_report_t *report)
{
    const pg_entry_t *entry = pg_lookup(book, id);
    if (!entry || !send || !report || revision != book->revision || !pg_validate_book(book, NULL)) return false;
    pg_run_resolved(&book->actions[entry->first], entry->count, revision, send, context, report);
    return true;
}

#endif
