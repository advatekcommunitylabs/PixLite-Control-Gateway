/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_CUE_RECEIPT_H
#define PIXLITE_CUE_RECEIPT_H

#include "pixlite_cue_plan.h"
#include <string.h>

namespace pg_sonoff {
constexpr unsigned kControllers = PG_CUE_TARGETS;
enum class Result : uint8_t { NotRun, Mixed, Queued, Unconfigured, Saved, WaitingForTime, Unreachable, Refused,
                    Stale, Superseded, Busy, Unknown, Accepted, Confirmed, Partial, MissingMedia };

// Playback and its dependent intensity are one result in the editor.
// A confirmed first step is still in progress until the second finishes.
inline Result row_result(const pg_output_t &row, pg_step_t step, Result outcome)
{
    if (row.playback && row.level) {
        if (step == PG_INTENSITY)
            return outcome == Result::Confirmed ? outcome : Result::Partial;
        if (outcome == Result::Confirmed) return Result::NotRun;
        if (outcome == Result::Accepted) return Result::Partial;
    }
    return outcome;
}

using Outcomes = Result[kControllers];

inline Result summary(const Outcomes &rows)
{
    Result overall = Result::NotRun;
    for (const Result row : rows) {
        if (row == Result::NotRun) continue;
        if (overall != Result::NotRun && overall != row) return Result::Mixed;
        overall = row;
    }
    return overall == Result::NotRun ? Result::Refused : overall;
}

// An opaque HTTP change token, scoped to this boot. Names and playback
// change the overview without invalidating an editor's saved revision.
// Fixed-width hex also covers counters above INT32_MAX on the ESP32.
struct OverviewToken {
    char text[41];

    OverviewToken(uint32_t session, uint32_t generation, uint32_t revision, uint32_t activity,
                  Result result, bool clock, bool fault)
    {
        const uint32_t flags = (unsigned(result) << 2) | (clock ? 2u : 0u) | (fault ? 1u : 0u);
        // Keep the input lock short and avoid the SDK's format buffers.
        char *p = text;
        const uint32_t fields[] = {session, generation, revision, activity, flags};
        for (uint32_t value : fields) {
            for (int shift = 28; shift >= 0; shift -= 4)
                *p++ = "0123456789abcdef"[(value >> shift) & 15];
        }
        *p = 0;
    }

    bool matches(const char *token) const { return token && !strcmp(text, token); }
};

// TLS setup, and sometimes dispatch, must take turns on the ESP32.
// Exclude time spent waiting for the other slot. Never revive a slot
// that had already used its own budget or trust a backwards clock.
inline int64_t after_peer(int64_t deadline, int64_t start, int64_t end)
{
    if (start < 0 || end < start || deadline <= start) return 0;
    const int64_t remaining = deadline - start;
    return remaining > INT64_MAX - end ? 0 : end + remaining;
}

// Complete both version requests before starting either socket's reuse
// clock. A stalled HTTPS peer can otherwise consume the full five seconds.
// Slots keep separate budgets, including when one probe fails early.
enum class SetupPhase { Version, Socket };
struct ChannelSetup {
    int64_t deadline;
    Result result;
};

template <typename Clock, typename Step>
void prepare_pair(ChannelSetup (&slots)[2], Clock now, Step step)
{
    const SetupPhase phases[] = {SetupPhase::Version, SetupPhase::Socket};
    for (const auto phase : phases) {
        for (unsigned i = 0; i < 2; ++i) {
            auto &slot = slots[i];
            if (slot.result != Result::NotRun) continue;
            const auto start = now();
            slot.result = start >= slot.deadline ? Result::Stale : step(i, phase, slot.deadline);
            auto &peer = slots[1-i];
            peer.deadline = after_peer(peer.deadline, start, now());
        }
    }
}

// Monotonic device times, independent of browser polling and site NTP.
// Keep just eight bytes per cue. A very long run or invalid clock sample
// omits the diagnostic instead of reporting a wrapped or capped duration.
struct CueTiming {
    uint16_t wait_ms, version_ms, socket_ms, total_ms;

    static uint16_t between(int64_t start, int64_t end, uint16_t prior = 0)
    {
        if (start < 0 || end < start) return UINT16_MAX;
        const int64_t ms = (end - start) / 1000 + prior;
        return ms < UINT16_MAX ? uint16_t(ms) : UINT16_MAX;
    }

    bool available() const
    {
        // Floor each interval independently. The unaccounted remainder
        // includes controller requests, readback and worker overhead.
        return total_ms && total_ms < UINT16_MAX &&
            unsigned(wait_ms) + version_ms + socket_ms <= total_ms;
    }
};

// Each saved cue has one RAM-only receipt. The caller holds the profile
// lock and resolves the cue ID in the same configuration as the job.
struct Receipt {
    uint32_t ticket;
    pg_source_t source;
    Result status;
    Outcomes outcomes;
    CueTiming timing;

    void admit(uint32_t id, pg_source_t input, bool accepted)
    {
        // A full queue must not steal the result of an earlier accepted run.
        if (accepted || status != Result::Queued)
            *this = {id, input, accepted ? Result::Queued : Result::Busy, {}, {}};
    }

    void publish(uint32_t id, const Outcomes &rows, Result overall, CueTiming elapsed = {})
    {
        if (!id || ticket != id || status != Result::Queued) return;
        memcpy(outcomes, rows, sizeof(outcomes));
        // A late reply cannot attach its time to a newer run of this cue.
        if (overall != Result::Queued) timing = elapsed;
        status = overall;
    }
};
} // namespace pg_sonoff

#endif
