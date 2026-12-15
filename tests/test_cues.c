/* SPDX-License-Identifier: MIT */
#include "pixlite_cues.h"
#undef NDEBUG
#include <assert.h>

static unsigned writes;
static pg_result_t first_result;
static pg_result_t send_action(void *context, uint32_t revision, unsigned target, const pg_action_t *action)
{
    (void)context;
    assert(revision == 7 && target < 3);
    ++writes;
    if (action->step == PG_PLAYBACK) {
        assert(action->payload == 9 && target < 2);
        return target ? PG_CONFIRMED : first_result;
    }
    assert(action->payload == 4);
    assert(target || first_result == PG_CONFIRMED);
    return PG_ACCEPTED;
}

int main(void)
{
    assert(pg_decide(PG_TOUCH, true, false, false) == PG_IGNORE);
    assert(pg_decide(PG_TOUCH, false, true, false) == PG_PROMPT);
    assert(pg_decide(PG_TOUCH, false, false, false) == PG_RUN);
    assert(pg_decide(PG_OSC, true, true, false) == PG_RUN);
    assert(pg_decide(PG_WEB, true, true, false) == PG_RUN);
    assert(pg_decide(PG_ZIGBEE, true, true, true) == PG_IGNORE);
    assert(pg_decide(PG_ZIGBEE, true, true, false) == PG_RUN);

    pg_entry_t entries[33];
    for (unsigned i = 0; i < 33; i++) entries[i] = (pg_entry_t){1000 + i, 0, 2, false};
    // The editor can list intensity first. Playback still governs that target.
    pg_action_t actions[] = {{7, PG_INTENSITY, 4}, {3, PG_PLAYBACK, 9}, {2, PG_PLAYBACK, 10}};
    pg_book_t book = {7, entries, 32, actions, 3, 7};
    pg_report_t report;
    uint16_t conflict;
    assert(pg_validate_book(&book, NULL));
    assert(!pg_dispatch(&book, 6, 1000, send_action, NULL, &report));
    assert(!pg_dispatch(&book, 7, 1, send_action, NULL, &report));
    book.count = 33;
    assert(!pg_dispatch(&book, 7, 1000, send_action, NULL, &report));
    book.count = 32;
    entries[31].id = 1000;
    assert(!pg_validate_book(&book, NULL));
    entries[31].id = 1031;
    entries[31].count = 3;
    assert(!pg_validate_book(&book, &conflict) && conflict == 2);
    assert(!pg_dispatch(&book, 7, 1031, send_action, NULL, &report));
    entries[31].count = 2;
    book.roster = 3;
    assert(!pg_validate_book(&book, NULL));
    book.roster = 7;
    assert(!writes);
    for (int state = PG_UNSENT; state <= PG_CONFIRMED; state++) {
        first_result = (pg_result_t)state;
        writes = 0;
        assert(pg_dispatch(&book, 7, 1031, send_action, NULL, &report));
        assert(writes == (state == PG_CONFIRMED ? 5u : 4u));
        assert(report.playback[0] == first_result);
        assert(report.intensity[0] == (state == PG_CONFIRMED ? PG_ACCEPTED : PG_BLOCKED));
        assert(report.playback[1] == PG_CONFIRMED && report.intensity[1] == PG_ACCEPTED);
        assert(report.playback[2] == PG_UNSENT && report.intensity[2] == PG_ACCEPTED);
        assert(report.playback[3] == PG_UNSENT && report.intensity[3] == PG_UNSENT);
    }
    return 0;
}
