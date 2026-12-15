/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_CUE_PLAN_H
#define PIXLITE_CUE_PLAN_H

#include "pixlite_cue_store.h"

/* The first action remains in the cue record. More actions share a bounded
 * pool across the book, so a small cue does not reserve 16 filenames. */
enum { PG_EXTRA_LIMIT = 32 };
typedef struct {
    uint32_t id;
    uint16_t targets, fade_ms, level_ms;
    uint8_t playback, loop, level, percent;
    char file[PG_MEDIA_NAME_CAPACITY];
    uint8_t reserved[2];
} pg_output_t;
typedef struct {
    uint32_t count;
    pg_output_t rows[PG_EXTRA_LIMIT];
} pg_extras_t;
typedef struct {
    uint32_t revision, id;
    uint16_t roster, count;
    pg_output_t rows[PG_CUE_TARGETS];
} pg_plan_t;

static inline pg_output_t pg_output(const pg_saved_cue_t *item)
{
    pg_output_t out;
    memset(&out, 0, sizeof(out));
    out.id = item->id;
    out.targets = item->targets;
    out.fade_ms = item->fade_ms;
    out.level_ms = item->level_ms;
    out.playback = item->playback;
    out.loop = item->loop;
    out.level = item->level;
    out.percent = item->percent;
    memcpy(out.file, item->file, sizeof(out.file));
    return out;
}

static inline bool pg_valid_output(const pg_output_t *row, uint16_t roster)
{
    pg_saved_cue_t item;
    memset(&item, 0, sizeof(item));
    item.name[0] = 'x';
    item.id = row->id;
    item.targets = row->targets;
    item.fade_ms = row->fade_ms;
    item.level_ms = row->level_ms;
    item.playback = row->playback;
    item.loop = row->loop;
    item.level = row->level;
    item.percent = row->percent;
    memcpy(item.file, row->file, sizeof(row->file));
    return pg_valid_record(&item, roster);
}

static inline bool pg_valid_outputs(const pg_store_t *store, const pg_extras_t *extra)
{
    if (!pg_valid_store(store) || !extra || extra->count > PG_EXTRA_LIMIT) return false;
    for (unsigned i = 0; i < extra->count; ++i) {
        const pg_output_t *a = &extra->rows[i];
        const pg_saved_cue_t *first = pg_resolve(store, PG_WEB, a->id, 0);
        if (!first || !pg_valid_output(a, store->roster) || (first->targets & a->targets)) return false;
        for (unsigned j = 0; j < i; ++j) {
            const pg_output_t *b = &extra->rows[j];
            if (a->id == b->id && (a->targets & b->targets)) return false;
        }
    }
    return true;
}

/* Rebuild just the pool for an independent draft. Removing a cue removes its
 * rows by stable ID, even when array positions shifted during the edit. */
static inline bool pg_replace_outputs(const pg_store_t *draft, pg_extras_t *out, const pg_extras_t *live,
                                      uint32_t id, const pg_output_t *rows, unsigned length)
{
    if (!id || !out || !live || live == out || live->count > PG_EXTRA_LIMIT ||
        length > PG_EXTRA_LIMIT || (length && !rows)) return false;
    out->count = 0;
    for (unsigned i = 0; i < live->count; ++i)
        if (live->rows[i].id != id) out->rows[out->count++] = live->rows[i];
    if (length > PG_EXTRA_LIMIT - out->count) return false;
    for (unsigned i = 0; i < length; ++i) {
        out->rows[out->count] = rows[i];
        out->rows[out->count++].id = id;
    }
    return pg_valid_outputs(draft, out);
}

static inline bool pg_capture_plan(const pg_store_t *store, const pg_extras_t *extra,
                                   uint32_t id, pg_plan_t *plan)
{
    if (!plan || !pg_valid_outputs(store, extra)) return false;
    const pg_saved_cue_t *first = pg_resolve(store, PG_WEB, id, 0);
    if (!first) return false;
    plan->id = id;
    plan->revision = store->revision;
    plan->roster = store->roster;
    plan->count = 1;
    plan->rows[0] = pg_output(first);
    for (unsigned i = 0; i < extra->count; ++i) {
        if (extra->rows[i].id != id) continue;
        if (plan->count >= PG_CUE_TARGETS) return false;
        plan->rows[plan->count++] = extra->rows[i];
    }
    return true;
}

/* Validate every row before the first write. payload refers to the immutable
 * action parameters, never to a mutable editor index or connection handle. */
typedef struct {
    uint16_t targets;
    uint8_t row[PG_CUE_TARGETS];
} pg_schedule_t;

static inline bool pg_schedule_plan(const pg_plan_t *plan, uint32_t revision, pg_schedule_t *schedule)
{
    if (!schedule) return false;
    memset(schedule,0,sizeof(*schedule));
    if (!plan || !plan->id || !plan->count || plan->count > PG_CUE_TARGETS ||
        !revision || revision != plan->revision) return false;
    uint16_t seen = 0;
    for (uint16_t i = 0; i < plan->count; ++i) {
        const pg_output_t *a = &plan->rows[i];
        if (a->id != plan->id || !pg_valid_output(a, plan->roster) || (seen & a->targets)) return false;
        seen |= a->targets;
        for (unsigned slot = 0; slot < PG_CUE_TARGETS; ++slot)
            if (a->targets & (1u << slot)) schedule->row[slot] = (uint8_t)i;
    }
    schedule->targets = seen;
    return true;
}

/* The transport claims each target exactly once. Different targets may run on
 * different workers. Keep dependent steps on one worker and one connection. */
static inline void pg_dispatch_target(const pg_plan_t *plan, const pg_schedule_t *schedule,
                                      unsigned target, pg_send_fn send, void *context, pg_report_t *report)
{
    if (!plan || !schedule || !send || !report || target >= PG_CUE_TARGETS ||
        !(schedule->targets & (1u << target))) return;
    const uint16_t i = schedule->row[target];
    if (i >= plan->count || !(plan->rows[i].targets & (1u << target))) return;
    const pg_output_t *row = &plan->rows[i];
    const pg_action_t playback = {row->targets, PG_PLAYBACK, i};
    const pg_action_t level = {row->targets, PG_INTENSITY, i};
    report->playback[target] = row->playback ? send(context,plan->revision,target,&playback) : PG_UNSENT;
    report->intensity[target] = !row->level ? PG_UNSENT :
        pg_can_adjust(row->playback != 0, report->playback[target]) ?
            send(context,plan->revision,target,&level) : PG_BLOCKED;
}

static inline bool pg_dispatch_plan(const pg_plan_t *plan, uint32_t revision, pg_send_fn send,
                                    void *context, pg_report_t *report)
{
    pg_schedule_t schedule;
    if (!send || !report || !pg_schedule_plan(plan, revision, &schedule)) return false;
    memset(report,0,sizeof(*report));
    for (unsigned i = 0; i < PG_CUE_TARGETS; ++i)
        pg_dispatch_target(plan,&schedule,i,send,context,report);
    return true;
}

#endif
