#pragma once

#include "esp_err.h"
#include "panel_group_playback.h"
#include "panel_observer.h"

typedef struct {
    const char *message;
    profile_controller_t controller;
    profile_cue_playback_t binding;
    pixlite_action_t action;
    pixlite_colour_selection_t colour;
    uint32_t revision;
    unsigned generation;
    unsigned group_count;
    char group_name[PROFILE_LABEL_BYTES];
    panel_group_member_t members[PROFILE_MAX_CONTROLLERS];
} panel_last_action_t;

static inline const char *panel_group_result_label(pixlite_play_result_t result)
{
    switch (result) {
    case PIXLITE_PLAY_VERIFIED: return "Readback confirmed";
    case PIXLITE_PLAY_REJECTED: return "Controller refused";
    case PIXLITE_PLAY_UNKNOWN: return "Outcome unknown. Check controller.";
    case PIXLITE_PLAY_ACCEPTED: return "Accepted, not verified";
    case PIXLITE_PLAY_PASSWORD: return "Credentials needed";
    case PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE:
    case PIXLITE_PLAY_MEDIA_MISSING: return "Media missing";
    case PIXLITE_PLAY_PLAYLIST_SCENE_MISSING: return "Scene missing from playlist";
    default: return "Blocked before sending";
    }
}

bool panel_read_last_action(uint32_t revision, unsigned generation, panel_last_action_t *snapshot);
bool panel_read_observations(uint32_t revision, unsigned generation, panel_observer_snapshot_t *snapshot);

static inline const char *panel_last_action_label(const panel_last_action_t *action)
{
    if (action->action == PIXLITE_ACTION_FILE) return action->binding.mode == PROFILE_CUE_FILE_LOOP ? "Play on loop" : "Play once";
    if (action->action == PIXLITE_ACTION_INTENSITY_SET) return "Set intensity override";
    if (action->action == PIXLITE_ACTION_INTENSITY_RELEASE) return "Release intensity override";
    if (action->action == PIXLITE_ACTION_COLOUR) return "Apply colour";
    return action->action == PIXLITE_ACTION_LIVE ? "Return to Live" : "Blank output";
}

esp_err_t web_preview_start(void);
