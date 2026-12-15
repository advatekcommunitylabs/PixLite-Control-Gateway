#include <assert.h>
#include <stdio.h>
#include "../main/panel_observer.h"

static void observe(panel_observer_t *state, size_t target, int64_t now, panel_observation_t result)
{
    bool catalogue;
    assert(panel_observer_next(state, now, &catalogue) == (int)target);
    assert(panel_observer_next(state, now, &catalogue) == -1);
    panel_observer_finish(state, target, now, result, catalogue);
}

int main(void)
{
    panel_observer_t state;
    panel_observer_reset(&state, PROFILE_MAX_CONTROLLERS);
    for (size_t i = 0; i < PROFILE_MAX_CONTROLLERS; ++i) {
        assert(!panel_observer_blocks_control(&state, i));
        assert(panel_observer_connection(&state, i, 0) == PANEL_CONNECTION_UNVERIFIED);
        observe(&state, i, 0, PANEL_OBSERVATION_OK);
        assert(state.entries[i].next_read == 5000 && state.entries[i].next_catalogue == 30000);
    }
    bool catalogue;
    assert(panel_observer_next(&state, 4999, &catalogue) == -1);
    assert(panel_observer_next(&state, 5000, &catalogue) == 0 && !catalogue);
    panel_observer_finish(&state, 1, 5000, PANEL_OBSERVATION_FAILED, false);
    assert(state.in_flight); /* Wrong target cannot release another reservation. */
    panel_observer_finish(&state, 0, 5000, PANEL_OBSERVATION_FAILED, false);
    assert(panel_observer_blocks_control(&state, 0));
    assert(panel_observer_connection(&state, 0, 7999) == PANEL_CONNECTION_ONLINE);
    assert(panel_observer_connection(&state, 0, 8000) == PANEL_CONNECTION_RECONNECTING);
    assert(panel_observer_connection(&state, 0, 20000) == PANEL_CONNECTION_OFFLINE);

    panel_observer_reset(&state, 1);
    observe(&state, 0, 0, PANEL_OBSERVATION_FAILED);
    observe(&state, 0, 1000, PANEL_OBSERVATION_FAILED);
    observe(&state, 0, 3000, PANEL_OBSERVATION_OK);
    assert(panel_observer_blocks_control(&state, 0));
    assert(panel_observer_connection(&state, 0, 3000) == PANEL_CONNECTION_RECONNECTING);
    observe(&state, 0, 5000, PANEL_OBSERVATION_FAILED);
    assert(state.entries[0].failure_at == 0 && !state.entries[0].recovering);
    observe(&state, 0, 9000, PANEL_OBSERVATION_OK);
    observe(&state, 0, 11000, PANEL_OBSERVATION_OK);
    assert(!panel_observer_blocks_control(&state, 0));
    assert(panel_observer_connection(&state, 0, 11000) == PANEL_CONNECTION_ONLINE);
    assert(state.entries[0].next_catalogue == 41000);
    observe(&state, 0, 16000, PANEL_OBSERVATION_ACCESS);
    assert(panel_observer_blocks_control(&state, 0));
    assert(panel_observer_connection(&state, 0, 16000) == PANEL_CONNECTION_ACCESS);
    assert(state.entries[0].next_read == 31000);
    panel_observer_wake(&state, 16001);
    observe(&state, 0, 16001, PANEL_OBSERVATION_OK);
    observe(&state, 0, 21001, PANEL_OBSERVATION_DEFERRED);
    assert(!panel_observer_blocks_control(&state, 0) && state.entries[0].next_read == 21251);
    int64_t now = 21251;
    for (size_t i = 0; i < 12; ++i) {
        observe(&state, 0, now, PANEL_OBSERVATION_FAILED);
        assert(state.entries[0].next_read > now && state.entries[0].next_read - now <= 30000);
        if (i >= 5) assert(state.entries[0].next_read - now == 30000);
        now = state.entries[0].next_read;
    }
    panel_observer_disconnect(&state, now);
    assert(state.entries[0].failure_at == 21251 && !state.in_flight);
    panel_observer_reset(&state, 2);
    panel_observer_disconnect(&state, 100);
    assert(panel_observer_blocks_control(&state, 0) && panel_observer_blocks_control(&state, 1));
    assert(panel_observer_connection(&state, 1, 15100) == PANEL_CONNECTION_OFFLINE);
    panel_observer_wake(&state, 101);
    observe(&state, 0, 101, PANEL_OBSERVATION_OK);
    observe(&state, 1, 101, PANEL_OBSERVATION_OK);
    observe(&state, 0, 2101, PANEL_OBSERVATION_OK);
    observe(&state, 1, 2101, PANEL_OBSERVATION_OK);
    assert(!panel_observer_blocks_control(&state, 1));
    panel_observer_reset(&state, PROFILE_MAX_CONTROLLERS + 1);
    assert(state.count == 0 && panel_observer_next(&state, 0, &catalogue) == -1);
    puts("Observer fairness, backoff, stable recovery, access, defer and link loss passed.");
}
