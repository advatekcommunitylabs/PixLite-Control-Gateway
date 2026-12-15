#pragma once

#include "panel_profile.h"

typedef enum {
    PANEL_CONNECTION_UNVERIFIED, PANEL_CONNECTION_ONLINE, PANEL_CONNECTION_RECONNECTING,
    PANEL_CONNECTION_OFFLINE, PANEL_CONNECTION_ACCESS,
} panel_connection_t;

typedef enum {
    PANEL_OBSERVATION_OK, PANEL_OBSERVATION_FAILED, PANEL_OBSERVATION_ACCESS, PANEL_OBSERVATION_DEFERRED,
} panel_observation_t;

typedef struct {
    bool observed, usable, lost, recovering, access_required, was_online;
    unsigned failures;
    int64_t failure_at, recovery_at, next_read, next_catalogue;
    panel_connection_t recovery_phase;
} panel_observer_entry_t;

typedef struct {
    size_t count, cursor, active;
    bool in_flight;
    panel_observer_entry_t entries[PROFILE_MAX_CONTROLLERS];
} panel_observer_t;

typedef struct {
    uint32_t revision;
    unsigned generation;
    int64_t published_at;
    size_t count;
    struct {
        char mac[sizeof(((profile_controller_t *)0)->mac)];
        panel_connection_t phase;
        bool blocked;
    } controllers[PROFILE_MAX_CONTROLLERS];
    uint64_t playing_slots; /* Saved page/slot indices, never visible tile positions. */
    bool missing_cues[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
} panel_observer_snapshot_t;

static inline const char *panel_connection_name(panel_connection_t phase)
{
    switch (phase) {
    case PANEL_CONNECTION_ONLINE: return "online";
    case PANEL_CONNECTION_RECONNECTING: return "reconnecting";
    case PANEL_CONNECTION_OFFLINE: return "offline";
    case PANEL_CONNECTION_ACCESS: return "access";
    default: return "unverified";
    }
}

void panel_observer_reset(panel_observer_t *observer, size_t count);
/* Reserves one due target until finish. Returns -1 when none can start. */
int panel_observer_next(panel_observer_t *observer, int64_t now_ms, bool *catalogue);
void panel_observer_finish(panel_observer_t *observer, size_t target, int64_t now_ms,
    panel_observation_t result, bool catalogue);
panel_connection_t panel_observer_connection(const panel_observer_t *observer, size_t target, int64_t now_ms);
bool panel_observer_blocks_control(const panel_observer_t *observer, size_t target);
void panel_observer_disconnect(panel_observer_t *observer, int64_t now_ms);
void panel_observer_wake(panel_observer_t *observer, int64_t now_ms);
