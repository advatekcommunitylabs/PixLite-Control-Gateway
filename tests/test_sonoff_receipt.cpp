/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <chrono>
#include <future>
#include <thread>
#include "pixlite_cue_queue.h"
#include "pixlite_cue_receipt.h"

using namespace pg_sonoff;

static void paired_setup()
{
    // The slow fixture holds a TLS version request past the reuse limit.
    // Regardless of order, the healthy socket must open just once, after it.
    for (int slow : {-1, 0, 1}) {
        ChannelSetup setup[2] = {{15000000, Result::NotRun}, {15000000, Result::NotRun}};
        unsigned probes = 0, opens[2]{};
        int64_t now = 0, opened[2]{};
        prepare_pair(setup, [&] { return now; }, [&](unsigned slot, SetupPhase phase, int64_t deadline) {
            if (phase == SetupPhase::Version) {
                assert(deadline - now == 15000000);
                ++probes;
                if (int(slot) == slow) {
                    now += 5010000;
                    return Result::Unreachable;
                }
                now += 1750000;
            } else {
                assert(probes == 2 && int(slot) != slow);
                assert(deadline - now == 13250000);
                ++opens[slot];
                now += 1740000;
                opened[slot] = now;
            }
            return Result::NotRun;
        });
        for (int i = 0; i < 2; ++i) {
            if (i == slow) {
                assert(setup[i].result == Result::Unreachable && !opens[i]);
            } else {
                assert(setup[i].result == Result::NotRun && opens[i] == 1);
                assert(setup[i].deadline - now == 11510000);
                pg_connection_key_t key = {"192.0.2.1", "000102030405", 7, 3, opened[i]};
                assert(pg_same_connection(&key, 7, 3, key.host, key.mac, now));
            }
        }
    }

    // One row has exhausted its budget before opening. The other has
    // been superseded in the meantime. Neither may start a transaction.
    ChannelSetup setup[2] = {{15000000, Result::NotRun}, {15000000, Result::NotRun}};
    int64_t now = 0;
    unsigned calls = 0;
    prepare_pair(setup, [&] { return now; }, [&](unsigned slot, SetupPhase phase, int64_t) {
        ++calls;
        if (phase == SetupPhase::Socket) {
            assert(slot == 1);
            return Result::Superseded;
        }
        now += slot ? 1000 : 15000000;
        return Result::NotRun;
    });
    assert(calls == 3 && setup[0].result == Result::Stale && setup[1].result == Result::Superseded);
}

static void latest_receipt()
{
    Receipt seen{};
    Outcomes first{Result::Confirmed};
    seen.admit(UINT32_MAX, PG_WEB, true);
    seen.publish(UINT32_MAX, first, Result::Queued);
    assert(seen.status == Result::Queued && seen.outcomes[0] == Result::Confirmed);
    assert(seen.outcomes[1] == Result::NotRun);

    // A full queue must not hide progress, even at a ticket rollover.
    seen.admit(1, PG_OSC, false);
    assert(seen.ticket == UINT32_MAX && seen.source == PG_WEB);
    assert(seen.status == Result::Queued && seen.outcomes[0] == Result::Confirmed);
    seen.admit(2, PG_ZIGBEE, true);
    assert(seen.ticket == 2 && seen.source == PG_ZIGBEE);
    seen.publish(UINT32_MAX, first, Result::Queued);
    seen.publish(UINT32_MAX, first, Result::Confirmed);
    assert(seen.status == Result::Queued && seen.outcomes[0] == Result::NotRun);

    Outcomes second{Result::Unreachable, Result::Confirmed};
    seen.publish(2, second, summary(second));
    seen.publish(2, first, Result::Queued);
    assert(seen.status == Result::Mixed && seen.outcomes[0] == Result::Unreachable);
    seen.admit(3, PG_WEB, false);
    assert(seen.status == Result::Busy && seen.outcomes[1] == Result::NotRun);
    seen.publish(3, first, Result::Confirmed);
    assert(seen.status == Result::Busy);
}

struct Fixture {
    pg_plan_t plan{};
    pg_pending_playback_t claimed{};
    Receipt seen{};
    Outcomes rows{};
    unsigned calls = 0;
};

static pg_result_t step(void *context, uint32_t revision, unsigned target, const pg_action_t *action)
{
    auto &f = *static_cast<Fixture *>(context);
    assert(revision == f.plan.revision && target < kControllers);
    const auto &row = f.plan.rows[action->payload];
    ++f.calls;
    Result outcome = Result::Confirmed;
    if (target == 0 && action->step == PG_PLAYBACK) {
        // A later accepted OSC cue replaces only the second controller.
        pg_saved_cue_t osc{};
        osc.id = 9;
        osc.playback = PG_CUE_BLANK;
        osc.targets = 2;
        pg_extras_t extra{};
        pg_claim_playback(&f.claimed, 8, &osc, &extra);
    } else if (target == 0) {
        assert(f.seen.outcomes[0] == Result::NotRun);
    } else if (target == 1) {
        assert(f.seen.outcomes[0] == Result::Confirmed);
        assert(action->step == PG_PLAYBACK && f.claimed.ticket[target] != 7);
        outcome = Result::Superseded;
    } else if (target == 2) {
        assert(f.seen.outcomes[1] == Result::Superseded && action->step == PG_INTENSITY);
        outcome = Result::Unreachable;
    } else {
        assert(f.seen.outcomes[2] == Result::Unreachable && action->step == PG_PLAYBACK);
        outcome = Result::Accepted;
    }
    f.rows[target] = row_result(row, action->step, outcome);
    if (f.rows[target] != Result::NotRun) f.seen.publish(7, f.rows, Result::Queued);
    assert(f.seen.status == Result::Queued);
    return outcome == Result::Confirmed ? PG_CONFIRMED : outcome == Result::Accepted ? PG_ACCEPTED :
           outcome == Result::Superseded ? PG_BLOCKED : PG_REJECTED;
}

static void multi_target()
{
    Fixture f;
    f.plan.id = 6;
    f.plan.revision = 2;
    f.plan.count = 2;
    f.plan.roster = 15;
    // Three controllers play Live then release intensity. The third controller
    // in roster order has an independent level action and no playback.
    auto &play = f.plan.rows[0];
    play.id = f.plan.id;
    play.playback = PG_CUE_LIVE;
    play.targets = 11;
    play.level = PG_RELEASE;
    auto &level = f.plan.rows[1];
    level.id = f.plan.id;
    level.targets = 4;
    level.level = PG_SET;
    level.percent = 25;
    f.seen.admit(7, PG_WEB, true);
    pg_report_t report{};
    assert(pg_dispatch_plan(&f.plan, 2, step, &f, &report));
    assert(f.calls == 5);
    assert(report.intensity[1] == PG_BLOCKED && report.intensity[3] == PG_BLOCKED);
    assert(f.seen.outcomes[3] == Result::Partial);
    f.seen.publish(7, f.rows, summary(f.rows));
    assert(f.seen.status == Result::Mixed);

    assert(row_result(play, PG_INTENSITY, Result::Stale) == Result::Partial);
    assert(row_result(play, PG_PLAYBACK, Result::Unknown) == Result::Unknown);
    play.level = PG_KEEP;
    assert(row_result(play, PG_PLAYBACK, Result::Accepted) == Result::Accepted);
    Outcomes none{};
    assert(summary(none) == Result::Refused);
    Outcomes same{Result::Confirmed, Result::NotRun, Result::Confirmed};
    assert(summary(same) == Result::Confirmed);
}

static void receipt_timing()
{
    static_assert(sizeof(CueTiming) == 8);
    // Use a long-running monotonic clock so truncating absolute microseconds
    // to a 32-bit device uptime cannot pass the rollover test.
    constexpr int64_t start = int64_t(UINT32_MAX) - 100;
    CueTiming timing{};
    assert(!timing.available());
    timing.wait_ms = CueTiming::between(start, start + 512349);
    timing.version_ms = CueTiming::between(start, start + 1500000);
    timing.version_ms = CueTiming::between(start, start + 1367200, timing.version_ms);
    timing.socket_ms = CueTiming::between(start, start + 1443100);
    timing.total_ms = CueTiming::between(start, start + 5099999);
    assert(timing.available() && timing.wait_ms == 512 && timing.version_ms == 2867);
    assert(timing.socket_ms == 1443 && timing.total_ms == 5099);
    Outcomes results{Result::Confirmed};
    Receipt seen{};
    seen.admit(1, PG_OSC, true);
    seen.publish(1, results, Result::Queued, timing);
    assert(!seen.timing.available());
    seen.publish(1, results, Result::Confirmed, timing);
    assert(seen.timing.available() && seen.timing.total_ms == 5099);
    seen.admit(2, PG_WEB, true);
    seen.publish(1, results, Result::Confirmed, timing);
    assert(!seen.timing.available());
    // Reusing an already open socket does not imply zero execution time.
    seen.publish(2, results, Result::Confirmed, {100,0,0,155});
    assert(seen.timing.available() && !seen.timing.socket_ms);
    seen.admit(3, PG_WEB, false);
    assert(!seen.timing.available());
    assert(CueTiming::between(start, start-1) == UINT16_MAX);
    assert(CueTiming::between(-1, start) == UINT16_MAX);
    assert(CueTiming::between(start, start+50000000, 20000) == UINT16_MAX);
    timing.total_ms = CueTiming::between(start, start+65535000);
    assert(!timing.available());
    timing.total_ms = 4000;
    assert(!timing.available());
}

static void conditional_overview()
{
    const OverviewToken token(UINT32_MAX, 2, 3, 4, Result::Queued, true, false);
    assert(strlen(token.text) == 40 && token.matches(token.text));
    assert(!token.matches(nullptr) && !token.matches("") && !token.matches(token.text+1));
    assert(!token.matches(OverviewToken(1,2,3,4,Result::Queued,true,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,3,3,4,Result::Queued,true,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,2,4,4,Result::Queued,true,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,2,3,5,Result::Queued,true,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,2,3,4,Result::Busy,true,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,2,3,4,Result::Queued,false,false).text));
    assert(!token.matches(OverviewToken(UINT32_MAX,2,3,4,Result::Queued,true,true).text));
}

// Exercise the shared scheduler with two real host threads. The fake
// transport deliberately withholds slot zero's reply until the other
// thread has completed every healthy row. This does not measure radio,
// TLS preflight or the maximum parallelism of a particular board.
struct SlowFixture {
    std::promise<void> started, release;
    unsigned calls[PG_CUE_TARGETS]{};
};

static pg_result_t slow_first(void *context, uint32_t revision, unsigned slot, const pg_action_t *action)
{
    auto &f = *static_cast<SlowFixture *>(context);
    assert(revision == 9 && slot < PG_CUE_TARGETS && action->payload == slot);
    const auto call = ++f.calls[slot];
    assert((call == 1 && action->step == PG_PLAYBACK) || (call == 2 && action->step == PG_INTENSITY));
    if (slot) return PG_CONFIRMED;
    assert(call == 1);
    f.started.set_value();
    assert(f.release.get_future().wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    return PG_UNCERTAIN;
}

static void independent_targets()
{
    pg_plan_t plan{};
    plan.id = 7;
    plan.revision = 9;
    plan.roster = UINT16_MAX;
    plan.count = PG_CUE_TARGETS;
    for (unsigned i = 0; i < plan.count; ++i) {
        auto &row = plan.rows[i];
        row.targets = uint16_t(1u << i);
        row.id = plan.id;
        row.playback = i % 2 ? PG_CUE_BLANK : PG_CUE_LIVE;
        row.level = PG_SET;
        row.percent = i;
    }
    pg_schedule_t schedule{};
    assert(pg_schedule_plan(&plan, plan.revision, &schedule));
    SlowFixture f;
    pg_report_t report{};
    auto started = f.started.get_future();
    std::thread stalled([&] {pg_dispatch_target(&plan, &schedule, 0, slow_first, &f, &report);});
    assert(started.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    for (unsigned i = 1; i < plan.count; ++i) {
        pg_dispatch_target(&plan, &schedule, i, slow_first, &f, &report);
        assert(f.calls[i] == 2 && report.playback[i] == PG_CONFIRMED && report.intensity[i] == PG_CONFIRMED);
    }
    f.release.set_value();
    stalled.join();
    assert(f.calls[0] == 1 && report.playback[0] == PG_UNCERTAIN && report.intensity[0] == PG_BLOCKED);
    assert(row_result(plan.rows[0], PG_PLAYBACK, Result::MissingMedia) == Result::MissingMedia);
}

int main()
{
    // Four seconds of setup leave eleven, even when the other socket
    // stalls for a full fifteen seconds before this row can continue.
    assert(after_peer(15000000, 4000000, 19000000) == 30000000);
    assert(after_peer(15000000, 15000000, 16000000) == 0);
    assert(after_peer(15000000, 15000001, 20000000) == 0);
    assert(after_peer(15000000, 100, 99) == 0);
    assert(after_peer(15000000, 10, INT64_MAX) == 0);
    paired_setup();
    independent_targets();
    conditional_overview();
    receipt_timing();
    latest_receipt();
    multi_target();
}
