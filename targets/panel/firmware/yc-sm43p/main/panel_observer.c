#include "panel_observer.h"

enum { STATUS_INTERVAL_MS = 5000, CATALOGUE_INTERVAL_MS = 30000, RECOVERY_MS = 2000 };

void panel_observer_reset(panel_observer_t *observer, size_t count)
{
    *observer = (panel_observer_t){.count = count <= PROFILE_MAX_CONTROLLERS ? count : 0};
}

panel_connection_t panel_observer_connection(const panel_observer_t *observer, size_t target, int64_t now)
{
    if (target >= observer->count) return PANEL_CONNECTION_UNVERIFIED;
    const panel_observer_entry_t *entry = &observer->entries[target];
    if (entry->access_required) return PANEL_CONNECTION_ACCESS;
    if (entry->recovering) return entry->recovery_phase;
    if (!entry->lost) return entry->usable ? PANEL_CONNECTION_ONLINE : PANEL_CONNECTION_UNVERIFIED;
    const int64_t elapsed = now >= entry->failure_at ? now - entry->failure_at : 0;
    if (elapsed >= 15000) return PANEL_CONNECTION_OFFLINE;
    if (elapsed >= 3000) return PANEL_CONNECTION_RECONNECTING;
    return entry->was_online ? PANEL_CONNECTION_ONLINE : PANEL_CONNECTION_UNVERIFIED;
}

bool panel_observer_blocks_control(const panel_observer_t *observer, size_t target)
{
    return target < observer->count && observer->entries[target].observed && !observer->entries[target].usable;
}

int panel_observer_next(panel_observer_t *observer, int64_t now, bool *catalogue)
{
    if (!catalogue || observer->in_flight || now < 0) return -1;
    for (size_t offset = 0; offset < observer->count; ++offset) {
        const size_t target = (observer->cursor + offset) % observer->count;
        if (observer->entries[target].next_read > now) continue;
        *catalogue = observer->entries[target].next_catalogue <= now;
        observer->cursor = (target + 1) % observer->count;
        observer->active = target;
        observer->in_flight = true;
        return (int)target;
    }
    return -1;
}

static void note_failure(panel_observer_entry_t *entry, int64_t now)
{
    if (!entry->lost) entry->failure_at = now;
    entry->lost = true;
    entry->observed = true;
    entry->usable = entry->recovering = entry->access_required = false;
    if (entry->failures < 6) ++entry->failures;
    const unsigned delay = 1000u << (entry->failures - 1);
    entry->next_read = now + (delay > 30000 ? 30000 : delay);
}

void panel_observer_disconnect(panel_observer_t *observer, int64_t now)
{
    observer->in_flight = false;
    for (size_t target = 0; target < observer->count; ++target) note_failure(&observer->entries[target], now);
}

void panel_observer_wake(panel_observer_t *observer, int64_t now)
{
    for (size_t target = 0; target < observer->count; ++target) {
        if (observer->entries[target].next_read > now) observer->entries[target].next_read = now;
    }
}

void panel_observer_finish(panel_observer_t *observer, size_t target, int64_t now,
    panel_observation_t result, bool catalogue)
{
    if (!observer->in_flight || target != observer->active || target >= observer->count || now < 0) return;
    observer->in_flight = false;
    panel_observer_entry_t *entry = &observer->entries[target];
    if (result == PANEL_OBSERVATION_DEFERRED) {
        entry->next_read = now + 250;
        return;
    }
    entry->observed = true;
    if (result == PANEL_OBSERVATION_ACCESS) {
        entry->access_required = true;
        entry->usable = entry->lost = entry->recovering = false;
        entry->next_read = now + 15000;
        return;
    }
    if (result == PANEL_OBSERVATION_FAILED) {
        note_failure(entry, now);
        return;
    }
    entry->access_required = false;
    if (entry->lost) {
        if (!entry->recovering) {
            entry->recovery_phase = panel_observer_connection(observer, target, now);
            entry->recovering = true;
            entry->recovery_at = now;
        }
        if (now - entry->recovery_at < RECOVERY_MS) {
            entry->next_read = now + RECOVERY_MS;
            return;
        }
    }
    entry->usable = entry->was_online = true;
    entry->lost = entry->recovering = false;
    entry->failures = 0;
    entry->next_read = now + STATUS_INTERVAL_MS;
    if (catalogue) entry->next_catalogue = now + CATALOGUE_INTERVAL_MS;
}
