#include "panel_identify.h"
#include <stdatomic.h>
#include <string.h>

static atomic_bool available;
static atomic_flag lock = ATOMIC_FLAG_INIT;
static struct {
    uint32_t token;
    unsigned generation;
    uint64_t offered, started;
    bool pending, committed, active;
} state;

static void expire(uint64_t now)
{
    if ((state.pending && (now < state.offered || now - state.offered >= PANEL_IDENTIFY_PENDING_MS)) ||
        (state.active && (now < state.started || now - state.started >= PANEL_IDENTIFY_MS)))
        memset(&state, 0, sizeof(state));
}

void panel_identify_ready(void) { atomic_store(&available, true); }
bool panel_identify_available(void) { return atomic_load(&available); }

bool panel_identify_offer(uint32_t token, unsigned generation, uint64_t now)
{
    if (!token || !generation || !panel_identify_available() || atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    const bool accepted = !state.pending && !state.active;
    if (accepted) {
        state.token = token; state.generation = generation; state.offered = now;
        state.pending = true; state.committed = false;
    }
    atomic_flag_clear(&lock);
    return accepted;
}

bool panel_identify_commit(uint32_t token, bool delivered, uint64_t now)
{
    if (atomic_flag_test_and_set(&lock)) return false;
    expire(now);
    const bool matches = state.pending && token && state.token == token;
    if (matches) {
        if (delivered) state.committed = true;
        else memset(&state, 0, sizeof(state));
    }
    atomic_flag_clear(&lock);
    return matches && delivered;
}

panel_identify_phase_t panel_identify_tick(uint64_t now, unsigned generation, uint32_t *elapsed)
{
    if (!elapsed || atomic_flag_test_and_set(&lock)) return PANEL_IDENTIFY_BUSY;
    expire(now);
    if (state.pending && state.generation != generation) memset(&state, 0, sizeof(state));
    if (state.pending && state.committed) {
        state.pending = false; state.active = true; state.started = now;
    }
    const bool active = state.active;
    *elapsed = active ? (uint32_t)(now - state.started) : 0;
    atomic_flag_clear(&lock);
    return active ? PANEL_IDENTIFY_ACTIVE : PANEL_IDENTIFY_IDLE;
}

void panel_identify_cancel(void)
{
    if (atomic_flag_test_and_set(&lock)) return;
    memset(&state, 0, sizeof(state));
    atomic_flag_clear(&lock);
}
