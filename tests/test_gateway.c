#include "pixlite_commands.h"
#include "pixlite_input.h"
#include "pixlite_cue_queue.h"
#include "pixlite_zigbee.h"
#include "pixlite_zigbee_event.h"

#include <stdlib.h>

/* Run the checks in release builds as well as debug builds. */
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static int queued_cues(void)
{
    const pg_connection_key_t key = {"192.0.2.10", "000102030405", 7, 3, 100};
    CHECK(pg_same_connection(&key, 7, 3, key.host, key.mac, 5000099));
    CHECK(!pg_same_connection(&key, 7, 3, key.host, key.mac, 5000100));
    CHECK(!pg_same_connection(&key, 7, 3, key.host, key.mac, 99));
    CHECK(!pg_same_connection(&key, 8, 3, key.host, key.mac, 101));
    CHECK(!pg_same_connection(&key, 7, 4, key.host, key.mac, 101));
    CHECK(!pg_same_connection(&key, 7, 3, "192.0.2.11", key.mac, 101));
    CHECK(!pg_same_connection(&key, 7, 3, key.host, "000102030406", 101));

    /* Bench trace. Live arrived at 3.223 s, Ember completed at 8.882 s. */
    CHECK(pg_queue_fresh(true, 3223000, 8882000));
    CHECK(!pg_queue_fresh(false, 3223000, 8882000));
    CHECK(pg_queue_fresh(true, 1, 15000000));
    CHECK(!pg_queue_fresh(true, 1, 15000001));
    CHECK(!pg_queue_fresh(false, 0, 2500000));
    CHECK(!pg_queue_fresh(true, 123, 122));

    pg_pending_playback_t pending = {0};
    pg_saved_cue_t cue = {0};
    pg_extras_t extra = {0};
    cue.id = 1;
    cue.playback = PG_CUE_FILE;
    cue.targets = 3;
    extra.count = 3;
    extra.rows[0].id = 1;
    extra.rows[0].targets = 4;
    extra.rows[0].playback = PG_CUE_LIVE;
    extra.rows[1].id = 1;
    extra.rows[1].targets = 8;
    extra.rows[1].level = PG_RELEASE;
    extra.rows[2].id = 2;
    extra.rows[2].targets = 8;
    extra.rows[2].playback = PG_CUE_BLANK;
    pg_claim_playback(&pending, UINT32_MAX, &cue, &extra);
    CHECK(pending.ticket[2] == UINT32_MAX && !pending.ticket[3]);
    cue.id = 2;
    cue.targets = 1;
    cue.playback = PG_CUE_LIVE;
    pg_claim_playback(&pending, 1, &cue, &extra);
    CHECK(pending.ticket[0] == 1 && pending.ticket[3] == 1);
    CHECK(pending.ticket[1] == UINT32_MAX && pending.ticket[2] == UINT32_MAX);
    cue.id = 3;
    cue.playback = PG_CUE_NONE;
    cue.level = PG_RELEASE;
    pg_claim_playback(&pending, 2, &cue, &extra);
    CHECK(pending.ticket[0] == 1);
    CHECK(pg_next_owns_probe(&pending, 0, 1, 8, 8, 1, 15000000));
    CHECK(!pg_next_owns_probe(&pending, 0, 1, 8, 8, 1, 15000001));
    CHECK(!pg_next_owns_probe(&pending, 0, 1, 8, 9, 1, 2));
    CHECK(!pg_next_owns_probe(&pending, 0, 2, 8, 8, 1, 2));
    CHECK(!pg_next_owns_probe(&pending, 1, 1, 8, 8, 1, 2));
    CHECK(!pg_next_owns_probe(&pending, 4, 0, 8, 8, 1, 2));
    CHECK(!pg_next_owns_probe(&pending, PG_CUE_TARGETS, 1, 8, 8, 1, 2));
    return 0;
}

static int overlapping_osc(void)
{
    static const uint8_t scene[] = "/pixlite/cue/1\0\0,\0\0\0";
    static const uint8_t live[] = "/pixlite/cue/32\0,\0\0\0";
    char alias[PG_CUE_ALIAS_CAPACITY];
    pg_store_t store = {0};
    store.count = 2;
    store.items[0].id = 17;
    store.items[0].osc = 1;
    store.items[0].playback = PG_CUE_FILE;
    store.items[0].targets = 3;
    store.items[1].id = 5;
    store.items[1].osc = 32;
    store.items[1].playback = PG_CUE_LIVE;
    store.items[1].targets = 1;
    pg_extras_t extra = {0};
    pg_pending_playback_t pending = {0};
    pg_osc_pacing_t gate = {0};
    const int64_t start = INT64_C(4294967000);
    CHECK(pg_osc_cue(scene, sizeof(scene) - 1, alias));
    const pg_saved_cue_t *first = pg_resolve(&store, PG_OSC, pg_osc_slot(alias, PG_CUE_LIMIT, NULL), 0);
    CHECK(first && pg_osc_admit(&gate, first->osc, start));
    pg_claim_playback(&pending, 21, first, &extra);
    CHECK(!pg_osc_admit(&gate, first->osc, start+50000));
    CHECK(!pg_osc_admit(&gate, 0, start+60000));
    CHECK(pg_osc_cue(live, sizeof(live) - 1, alias));
    const pg_saved_cue_t *second = pg_resolve(&store, PG_OSC, pg_osc_slot(alias, PG_CUE_LIMIT, NULL), 0);
    CHECK(second && pg_osc_admit(&gate, second->osc, start+100000));
    pg_claim_playback(&pending, 22, second, &extra);
    CHECK(pending.ticket[0] == 22 && pending.ticket[1] == 21);
    /* Skip setup for the superseded row, but retain the other controller
     * and standalone intensity. Recheck after a later admission too. */
    CHECK(pg_playback_replaced(&pending, 0, 21, true));
    CHECK(!pg_playback_replaced(&pending, 0, 21, false));
    CHECK(!pg_playback_replaced(&pending, 1, 21, true));
    CHECK(!pg_playback_replaced(&pending, 0, 22, true));
    pg_claim_playback(&pending, 23, first, &extra);
    CHECK(pg_playback_replaced(&pending, 1, 21, true));
    CHECK(pg_playback_replaced(&pending, 0, 22, true));
    CHECK(!pg_playback_replaced(&pending, 1, 23, true));
    CHECK(pg_playback_replaced(&pending, PG_CUE_TARGETS, 23, true));
    CHECK(!pg_osc_admit(&gate, 1, start+499999));
    CHECK(pg_osc_admit(&gate, 1, start+500000));
    CHECK(!pg_osc_admit(&gate, 32, start+599999));
    CHECK(pg_osc_admit(&gate, 32, start+600000));
    CHECK(!pg_osc_admit(&gate, 1, start+999999));
    CHECK(pg_osc_admit(&gate, 0, start+1000000));
    CHECK(!pg_osc_admit(&gate, 1, start+1249999));
    CHECK(pg_osc_admit(&gate, 0, start+1250000));
    CHECK(!pg_osc_admit(&gate, 1, start));
    CHECK(!pg_osc_admit(&gate, PG_CUE_LIMIT+1, start+2000000));

    pg_osc_pacing_t repeats = {0};
    for (int i = 0; i < 40; ++i)
        CHECK(pg_osc_admit(&repeats, 3, start+i*50000) == (i%5 == 0));
    return 0;
}

/* A generic six-key remote may use the same command on six endpoints.
 * Exercise the event and cue layers independently of the deployed USB
 * profile, which currently permits eight saved inputs across all remotes. */
static int six_key_events(void)
{
    const uint64_t remote = UINT64_C(0x00124b0001234567);
    pg_store_t store = {.version=1, .revision=18, .roster=UINT16_MAX};
    for (unsigned key = 1; key <= 6; ++key) {
        const uint32_t events[] = {
            pg_zigbee_event((uint8_t)key, 6, 1, 0, 0),
            pg_zigbee_event((uint8_t)key, 8, 5, 2, 1),
            pg_zigbee_event((uint8_t)key, 8, 7, 0, 0)
        };
        for (unsigned gesture = 0; gesture < 3; ++gesture) {
            const uint32_t event = events[gesture];
            CHECK(pg_zigbee_valid_event(event));
            CHECK(!pg_resolve(&store, PG_ZIGBEE, event, remote));
            pg_saved_cue_t *cue = &store.items[store.count++];
            cue->device = remote;
            cue->event = event;
            cue->id = store.count;
            cue->targets = UINT16_MAX;
            cue->level = PG_SET;
            cue->percent = (uint8_t)(store.count * 5);
            snprintf(cue->name, sizeof(cue->name), "Key %u action %u", key, gesture);
            CHECK(pg_valid_store(&store));
        }
    }
    CHECK(store.count == 18);
    for (unsigned i = 0; i < store.count; ++i) {
        const uint32_t event = store.items[i].event;
        CHECK(!pg_resolve(&store, PG_ZIGBEE, event, remote + 1));
        const pg_saved_cue_t *found = pg_resolve(&store, PG_ZIGBEE, event, remote);
        CHECK(found == &store.items[i] && found->targets == UINT16_MAX);
    }
    return 0;
}

int main(void)
{
    CHECK(overlapping_osc() == 0);
    CHECK(queued_cues() == 0);
    CHECK(six_key_events() == 0);
    char command[PG_COMMAND_CAPACITY];
    pg_cue_t cue = {PG_CUE_FILE, "Entry \"red\".pl", true};
    CHECK(pg_encode_cue(&cue, 42, command, sizeof(command)) != 0);
    CHECK(strcmp(command, "{\"req\":\"modePlayback\",\"id\":42,\"params\":{\"op\":\"File\",\"file\":\"Entry \\\"red\\\".pl\",\"cnt\":0}}") == 0);
    CHECK(pg_encode_cue(&cue, 42, command, 12) == 0 && command[0] == 0);
    CHECK(pg_encode_cue(&cue, 0, command, sizeof(command)) == 0);
    memset(cue.filename, 'x', sizeof(cue.filename));
    CHECK(pg_encode_cue(&cue, 42, command, sizeof(command)) == 0);
    cue.kind = PG_CUE_BLANK;
    CHECK(pg_encode_cue(&cue, 42, command, sizeof(command)) != 0);
    CHECK(strcmp(command, "{\"req\":\"modePlayback\",\"id\":42,\"params\":{\"op\":\"Blank\"}}") == 0);
    cue.kind = PG_CUE_LIVE;
    CHECK(pg_encode_cue(&cue, 42, command, sizeof(command)) != 0);
    CHECK(strcmp(command, "{\"req\":\"modeLive\",\"id\":42,\"params\":{\"fadeMs\":0}}") == 0);
    CHECK(pg_encode_cue_with_fade(&cue, 42, 1500, command, sizeof(command)) != 0);
    CHECK(strcmp(command, "{\"req\":\"modeLive\",\"id\":42,\"params\":{\"fadeMs\":1500}}") == 0);
    cue.kind = PG_CUE_BLANK;
    CHECK(pg_encode_cue_with_fade(&cue, 42, 2000, command, sizeof(command)) != 0);
    CHECK(strcmp(command, "{\"req\":\"modePlayback\",\"id\":42,\"params\":{\"op\":\"Blank\",\"fadeMs\":2000}}") == 0);

    char alias[PG_CUE_ALIAS_CAPACITY];
    static const uint8_t press[] = "/pixlite/cue/welcome\0\0\0\0,f\0\0\x3f\x80\0\0";
    static const uint8_t immediate[] = "/pixlite/cue/live\0\0\0,\0\0\0";
    static const uint8_t release[] = "/pixlite/cue/welcome\0\0\0\0,f\0\0\0\0\0\0";
    static const uint8_t wildcard[] = "/pixlite/cue/*\0\0,\0\0\0";
    static const uint8_t bundle[] = "#bundle\0\0\0\0\0\0\0\0\1";
    CHECK(pg_osc_cue(press, sizeof(press) - 1, alias) && strcmp(alias, "welcome") == 0);
    CHECK(pg_osc_cue(immediate, sizeof(immediate) - 1, alias) && strcmp(alias, "live") == 0);
    const char *const legacy_osc[] = {"single", "double", "long"};
    static const uint8_t numbered[] = "/pixlite/cue/2\0\0,f\0\0\x3f\x80\0";
    CHECK(pg_osc_cue(numbered, sizeof(numbered), alias) && pg_osc_slot(alias, 3, legacy_osc) == 2);
    CHECK(pg_osc_slot("1", 3, legacy_osc) == pg_osc_slot("single", 3, legacy_osc));
    CHECK(pg_osc_slot("2", 3, legacy_osc) == pg_osc_slot("double", 3, legacy_osc));
    CHECK(pg_osc_slot("3", 3, legacy_osc) == pg_osc_slot("long", 3, legacy_osc));
    CHECK(!pg_osc_slot("4", 3, legacy_osc) && !pg_osc_slot("01", 3, legacy_osc));
    CHECK(!pg_osc_slot("1a", 3, legacy_osc) && !pg_osc_slot("0", 3, legacy_osc));
    CHECK(!pg_osc_slot("4294967297", UINT32_MAX, NULL));
    CHECK(!pg_osc_cue(release, sizeof(release) - 1, alias) && alias[0] == 0);
    CHECK(!pg_osc_cue(wildcard, sizeof(wildcard) - 1, alias));
    CHECK(!pg_osc_cue(bundle, sizeof(bundle) - 1, alias));
    for (size_t length = 0; length < sizeof(press) - 1; ++length) CHECK(!pg_osc_cue(press, length, alias));
    uint8_t junk[PG_OSC_MAX_PACKET + 4];
    memset(junk, 'X', sizeof(junk));
    CHECK(!pg_osc_cue(junk, sizeof(junk), alias));
    CHECK(!pg_osc_cue(junk, sizeof(junk) - 4, alias));
    CHECK(pg_sonoff_cue_index("SNZB-01P", 6, 0, 1, 2) == 0);
    CHECK(pg_sonoff_cue_index("SNZB-01P", 6, 0, 1, 1) == 1);
    CHECK(pg_sonoff_cue_index("SNZB-01P", 6, 0, 1, 0) == 2);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 6, 0, 1, 1) == 0);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 6, 0, 1, 0) == 1);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 6, 0, 1, 2) == -1);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 8, 0, 1, 0) == -1);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 6, 1, 1, 1) == -1);
    CHECK(pg_sonoff_cue_index("TRADFRI on/off switch", 6, 0, 2, 1) == -1);
    CHECK(pg_sonoff_cue_index(NULL, 6, 0, 1, 1) == -1);
    CHECK(pg_sonoff_cue_index("RODRET Dimmer", 6, 0, 1, 1) == -1);
    CHECK(pg_zigbee_event(2, 6, 1, 0, 0) == 0x02060100);
    CHECK(pg_zigbee_event(128, 6, 1, 0, 0) == UINT32_C(0x80060100));
    CHECK(pg_zigbee_event(240, 6, 1, 0, 0) == UINT32_C(0xf0060100));
    CHECK(pg_zigbee_valid_event(UINT32_C(0xf0060100)));
    CHECK(!pg_zigbee_event(241, 6, 1, 0, 0));
    CHECK(pg_zigbee_event(1, 8, 5, 2, 1) == 0x01080501);
    CHECK(pg_zigbee_event(1, 8, 7, 0, 0) == 0x01080700);
    CHECK(!pg_zigbee_event(1, 6, 1, 1, 0));
    CHECK(!pg_zigbee_event(1, 8, 5, 2, 2));
    CHECK(!pg_zigbee_event(1, 5, 1, 0, 0));
    CHECK(pg_zigbee_valid_event(0x01080501) && !pg_zigbee_valid_event(0x01080502));
    CHECK(!pg_zigbee_valid_event(0x02060101) && !pg_zigbee_valid_event(0xff060100));
    pg_sonoff_zigbee_state_t state = {0};
    const uint64_t installed = 0x100, selected = 0x200;
    pg_sonoff_frame_t on = {selected, 2000, 1, 12};
    pg_sonoff_frame_t other = {installed, 2100, 1, 13};
    CHECK(strcmp(pg_sonoff_learning_status(&state, 0), "idle") == 0);
    CHECK(pg_sonoff_route_frame(&state, installed, on, 0) == -1);
    pg_sonoff_arm_learning(&state, selected, 1000);
    CHECK(pg_sonoff_learning_sender(&state, selected, 1000));
    CHECK(!pg_sonoff_learning_sender(&state, installed, 1000));
    CHECK(!pg_sonoff_learning_sender(&state, selected, 1000 + PG_SONOFF_LEARN_US));
    CHECK(pg_sonoff_route_frame(&state, installed, other, 0) == 0);
    CHECK(pg_sonoff_route_frame(&state, installed, on, -1) == -1);
    CHECK(strcmp(pg_sonoff_learning_status(&state, 2200), "waiting") == 0);
    on.time_us = 2250;
    CHECK(pg_sonoff_route_frame(&state, installed, on, 0) == -1);
    CHECK(strcmp(pg_sonoff_learning_status(&state, on.time_us), "single") == 0);
    other.time_us = 2260;
    CHECK(pg_sonoff_route_frame(&state, installed, other, 0) == -1);
    other.transaction++;
    other.time_us = 2270;
    CHECK(pg_sonoff_route_frame(&state, installed, other, 0) == 0);

    pg_sonoff_frame_t off = {selected, 2300, 0, 14};
    CHECK(pg_sonoff_route_frame(&state, installed, off, 1) == -1);
    CHECK(strcmp(pg_sonoff_learning_status(&state, 2400), "single") == 0);
    state.learn_sender = 0;
    CHECK(strcmp(pg_sonoff_learning_status(&state, 2400), "idle") == 0);
    off.time_us += PG_SONOFF_DUPLICATE_US;
    off.transaction++;
    CHECK(pg_sonoff_route_frame(&state, selected, off, 1) == 1);
    on.time_us += 2 * PG_SONOFF_DUPLICATE_US;
    CHECK(pg_sonoff_route_frame(&state, selected, on, 0) == -1);

    pg_sonoff_arm_learning(&state, selected, on.time_us);
    other.time_us = on.time_us + PG_SONOFF_LEARN_US;
    CHECK(strcmp(pg_sonoff_learning_status(&state, other.time_us), "expired") == 0);
    CHECK(pg_sonoff_route_frame(&state, installed, other, 0) == 0);
    CHECK(pg_sonoff_route_frame(&state, installed, other, 0) == -1);

    state = (pg_sonoff_zigbee_state_t){0};
    pg_sonoff_arm_learning(&state, selected, 1000);
    on.time_us = 1100;
    off.time_us = 1200;
    CHECK(pg_sonoff_route_frame(&state, selected, on, 0) == -1);
    CHECK(pg_sonoff_route_frame(&state, selected, off, 1) == -1);
    state.learn_sender = 0;
    off.time_us = 1300;
    CHECK(pg_sonoff_route_frame(&state, selected, off, 1) == -1);
    off.transaction++;
    off.time_us = 1400;
    CHECK(pg_sonoff_route_frame(&state, selected, off, 1) == 1);

    /* A physical double has two transactions. A retransmission does not. */
    state = (pg_sonoff_zigbee_state_t){0};
    on.time_us = 1000;
    off.time_us = 1001;
    int64_t due = 0;
    CHECK(pg_sonoff_rocker_tap(&due, 0, on.time_us, false) == 0 && due == 0);
    CHECK(pg_sonoff_route_frame(&state, selected, on, 0) == 0);
    CHECK(pg_sonoff_rocker_tap(&due, 0, on.time_us, true) == -1 && due == 1000 + PG_SONOFF_DOUBLE_TAP_US);
    CHECK(pg_sonoff_route_frame(&state, selected, off, 1) == 1);
    ++on.time_us;
    CHECK(pg_sonoff_route_frame(&state, selected, on, 0) == -1);
    ++on.transaction;
    CHECK(pg_sonoff_route_frame(&state, selected, on, 0) == 0);
    CHECK(pg_sonoff_rocker_tap(&due, 0, on.time_us, true) == 3 && due == 0);
    CHECK(pg_sonoff_rocker_tap(&due, 1, off.time_us, true) == -1);
    CHECK(pg_sonoff_rocker_tap(&due, 1, due - 1, true) == 4 && due == 0);
    puts("Gateway core checks passed");
    return 0;
}
