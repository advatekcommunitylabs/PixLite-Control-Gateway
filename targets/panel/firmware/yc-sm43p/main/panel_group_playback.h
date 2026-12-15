#pragma once

#include "pixlite_verify.h"

// Mask positions always refer to the controller roster, even when the
// group contains only a few non-adjacent members.
static inline uint16_t panel_group_available(uint16_t members, uint16_t offline, uint16_t missing)
{
    return (uint16_t)(members & ~(offline | missing));
}

typedef struct {
    profile_controller_t controller;
    profile_cue_playback_t binding;
    pixlite_play_result_t result;
} panel_group_member_t;

// Both review surfaces describe the captured row, even if another member
// failed or was skipped. A missing file is different from an offline device.
static inline const char *panel_member_action(const panel_group_member_t *member)
{
    switch (member->binding.mode) {
    case PROFILE_CUE_FILE_ONCE: return "Play once";
    case PROFILE_CUE_FILE_LOOP: return "Loop until stopped";
    case PROFILE_CUE_LIVE: return "Return to Live";
    case PROFILE_CUE_BLANK: return "Blank output";
    case PROFILE_CUE_COLOUR: return "Apply colour";
    default: return NULL;
    }
}

// Strip only a validated media extension for display. Dispatch and JSON keep
// the original filename, including its suffix.
static inline void panel_member_title(const panel_group_member_t *member, char *title)
{
    const char *file = member->binding.file;
    size_t length = 0;
    if (member->binding.mode <= PROFILE_CUE_FILE_LOOP && pixlite_valid_media_name(file))
        length = (size_t)(strrchr(file, '.') - file);
    memcpy(title, file, length);
    title[length] = 0;
}

// Build a fresh request from the reviewed binding. Never inherit the first
// controller's filename, repeat choice, colour channels or intensity fields.
// Schema 18 authorises one playback kind per group. A different kind cannot
// bypass the group's confirmation or colour preflight by appearing in a row.
static inline bool panel_member_request(const panel_group_member_t *member,
    const pixlite_play_request_t *approved, const pixlite_colour_selection_t *colour,
    pixlite_play_request_t *out)
{
    const profile_cue_playback_t *binding = &member->binding;
    if (!approved->authorized || !member->controller.mac[0] ||
        memcmp(binding->mac, member->controller.mac, sizeof(binding->mac)) != 0) return false;
    pixlite_play_request_t next = {.authorized = approved->authorized, .context = approved->context};
    switch (binding->mode) {
    case PROFILE_CUE_FILE_ONCE:
    case PROFILE_CUE_FILE_LOOP:
        if (!pixlite_valid_media_name(binding->file)) return false;
        next.action = PIXLITE_ACTION_FILE;
        next.file = binding->file;
        next.loop = binding->mode == PROFILE_CUE_FILE_LOOP;
        break;
    case PROFILE_CUE_LIVE: next.action = PIXLITE_ACTION_LIVE; break;
    case PROFILE_CUE_BLANK: next.action = PIXLITE_ACTION_BLANK; break;
    case PROFILE_CUE_COLOUR:
        if (!colour) return false;
        next.action = PIXLITE_ACTION_COLOUR;
        next.colour = *colour;
        break;
    default: return false;
    }
    if (next.action != approved->action || (next.action != PIXLITE_ACTION_FILE && binding->file[0])) return false;
    *out = next;
    return true;
}
