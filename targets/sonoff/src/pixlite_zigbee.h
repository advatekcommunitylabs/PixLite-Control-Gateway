/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* The caller already checks the HA profile, unicast delivery and ZCL framing. */
static inline int pg_sonoff_cue_index(const char *model, uint16_t cluster, uint16_t group,
                                      uint8_t endpoint, uint8_t command)
{
    if (!model || cluster != 6 || group || endpoint != 1 || command > 2) return -1;
    if (strcmp(model, "TRADFRI on/off switch") == 0) {
        /* Short On/Off use the first two cue slots. Ignore Toggle and level commands. */
        return command == 1 ? 0 : command == 0 ? 1 : -1;
    }
    if (strcmp(model, "SNZB-01P") == 0) {
        /* Toggle, On and Off represent single, double and long press. */
        return command == 2 ? 0 : command == 1 ? 1 : 2;
    }
    // An incomplete device interview must never pick the other model's mapping.
    return -1;
}

typedef struct {
    uint64_t sender;
    int64_t time_us;
    uint8_t command;
    uint8_t transaction;
} pg_sonoff_frame_t;

typedef struct {
    uint64_t learn_sender;
    int64_t learn_until_us;
    int learned_cue;
    pg_sonoff_frame_t last[3];
    pg_sonoff_frame_t captured;
} pg_sonoff_zigbee_state_t;

enum { PG_SONOFF_LEARN_US = 15000000, PG_SONOFF_DUPLICATE_US = 1000000, PG_SONOFF_DOUBLE_TAP_US = 350000 };

/* Flush expired taps before routing another frame. Only assigned doubles delay singles. */
static inline int pg_sonoff_rocker_tap(int64_t *due, int index, int64_t now, bool allow_double)
{
    if (!allow_double) return index;
    if (*due && now < *due) {
        *due = 0;
        return index + 3;
    }
    *due = now + PG_SONOFF_DOUBLE_TAP_US;
    return -1;
}

static inline void pg_sonoff_arm_learning(pg_sonoff_zigbee_state_t *state, uint64_t sender, int64_t now)
{
    state->learn_sender = sender;
    state->learn_until_us = now + PG_SONOFF_LEARN_US;
    state->learned_cue = -1;
}

static inline bool pg_sonoff_learning_sender(const pg_sonoff_zigbee_state_t *state, uint64_t sender, int64_t now)
{
    return sender && sender == state->learn_sender && now < state->learn_until_us;
}

static inline const char *pg_sonoff_learning_status(const pg_sonoff_zigbee_state_t *state, int64_t now)
{
    static const char *const inputs[] = { "single", "double", "long" };
    if (!state->learn_sender) return "idle";
    if (state->learned_cue >= 0) return inputs[state->learned_cue];
    return now < state->learn_until_us ? "waiting" : "expired";
}

static inline int pg_sonoff_recent_frame(pg_sonoff_frame_t previous, pg_sonoff_frame_t frame, int64_t window)
{
    return previous.sender == frame.sender && previous.command == frame.command &&
           previous.transaction == frame.transaction && frame.time_us - previous.time_us < window;
}

/* Return a cue to dispatch, or -1 for ignored frames and learning. */
static inline int pg_sonoff_route_frame(pg_sonoff_zigbee_state_t *state, uint64_t configured,
                                        pg_sonoff_frame_t frame, int cue)
{
    const bool learning = pg_sonoff_learning_sender(state, frame.sender, frame.time_us);
    const uint64_t sender = learning ? state->learn_sender : configured;
    if (cue < 0 || cue > 2 || frame.command > 2 || !sender || sender != frame.sender ||
        pg_sonoff_recent_frame(state->last[frame.command], frame, PG_SONOFF_DUPLICATE_US) ||
        pg_sonoff_recent_frame(state->captured, frame, PG_SONOFF_LEARN_US)) return -1;
    if (frame.sender == configured) {
        // Keep the running button's duplicate history when learning a different sender.
        state->last[frame.command] = frame;
    }
    if (!learning) return cue;
    if (state->learned_cue < 0) {
        state->learned_cue = cue;
        // Keep the captured frame across cancellation so a retry cannot fire a cue.
        state->captured = frame;
    }
    return -1;
}
