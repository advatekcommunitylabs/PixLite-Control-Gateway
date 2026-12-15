/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_CUE_QUEUE_H
#define PIXLITE_CUE_QUEUE_H

#include "pixlite_cue_plan.h"

/* Only consecutive work for the same authorised target can share an open
 * connection. Even a sustained burst must periodically renegotiate access. */
typedef struct {
    char host[16], mac[13];
    uint32_t revision, local;
    int64_t opened;
} pg_connection_key_t;

static inline bool pg_same_connection(const pg_connection_key_t *key, uint32_t revision,
                                      uint32_t local, const char *host, const char *mac, int64_t now)
{
    return key->opened > 0 && now >= key->opened && now - key->opened < 5000000 &&
           local && key->local == local && key->revision == revision &&
           !strcmp(key->host, host) && !strcmp(key->mac, mac);
}

/* Saved cues can wait behind one normal verified controller transaction.
 * Keep the shorter window for legacy inputs, including relative dimming.
 * Neither budget scales with the queue depth or number of controllers. */
enum { PG_SAVED_WAIT_US = 15000000, PG_LEGACY_WAIT_US = 2500000 };

static inline bool pg_queue_fresh(bool saved, int64_t received, int64_t now)
{
    return received >= 0 && now >= received &&
           now - received < (saved ? PG_SAVED_WAIT_US : PG_LEGACY_WAIT_US);
}

/* OSC numbers identify saved cues. Allow a different follow-up (for
 * example, Live after a scene) without treating it as a repeat. At most
 * two mapped requests enter any half-second window, so a stream cannot
 * exceed four per second. Slot zero denotes any legacy USB action. */
typedef struct {
    int64_t previous_us, last_us;
    unsigned last_slot;
} pg_osc_pacing_t;

static inline bool pg_osc_admit(pg_osc_pacing_t *gate, unsigned slot, int64_t now)
{
    if (slot > PG_CUE_LIMIT || now <= 0 || now < gate->last_us) return false;
    if (gate->previous_us && now - gate->previous_us < 500000) return false;
    if (gate->last_us && now - gate->last_us < 250000 &&
        (!slot || !gate->last_slot || slot == gate->last_slot)) return false;
    gate->previous_us = gate->last_us;
    gate->last_us = now;
    gate->last_slot = slot;
    return true;
}

/* Only accepted saved jobs own playback. Called under the profile lock.
 * Equality is sufficient even at ticket rollover. A pending job cannot
 * survive another 2^32 admissions in the bounded queue. */
typedef struct {
    uint32_t ticket[PG_CUE_TARGETS];
} pg_pending_playback_t;

/* Consult under the same lock as admission. A newer playback claim
 * replaces only that target's pending playback, never an independent
 * level action. This predicate can be checked before costly setup and
 * again at the transaction boundary, never between dependent steps. */
static inline bool pg_playback_replaced(const pg_pending_playback_t *pending, unsigned slot,
                                        uint32_t ticket, bool playback)
{
    return slot >= PG_CUE_TARGETS || (playback && pending->ticket[slot] != ticket);
}

/* Finish only a probe that has already started for the next queued
 * playback owner. A later ticket or an intensity-only job cannot borrow
 * the probe. The normal socket expiry and identity checks still apply. */
static inline bool pg_next_owns_probe(const pg_pending_playback_t *pending, unsigned slot,
                                      uint32_t ticket, uint32_t revision, uint32_t next_revision,
                                      int64_t received, int64_t now)
{
    return slot < PG_CUE_TARGETS && ticket && pending->ticket[slot] == ticket &&
           revision == next_revision && pg_queue_fresh(true, received, now);
}

static inline void pg_claim_playback(pg_pending_playback_t *pending, uint32_t ticket,
                                     const pg_saved_cue_t *cue, const pg_extras_t *extra)
{
    uint16_t mask = cue->playback ? cue->targets : 0;
    for (unsigned i = 0; i < extra->count; ++i) {
        const pg_output_t *row = &extra->rows[i];
        if (row->id == cue->id && row->playback) mask |= row->targets;
    }
    for (unsigned i = 0; i < PG_CUE_TARGETS; ++i)
        if (mask & (1u << i)) pending->ticket[i] = ticket;
}

#endif
