#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "pixlite_media.h"
#include "pixlite_colour_math.h"

enum { PROFILE_MAX_PAGES = 8, PROFILE_MAX_CUES = 6, PROFILE_LABEL_BYTES = 25,
       PROFILE_PAGE_ID_BYTES = 65, PROFILE_CUE_ID_BYTES = 25,
       PROFILE_WAKE_TITLE_BYTES = 41, PROFILE_SCHEMA_VERSION = 18,
       PROFILE_MAX_CONTROLLERS = 16, PROFILE_MAX_GROUPS = 8 };

typedef struct {
    char mac[13];
    char ip[16];
    char model[64];
} profile_controller_t;

/* Membership refers to the controller array in the same atomic profile record.
 * Wire/backup membership uses MACs, so roster reordering does not retarget a group. */
typedef struct {
    char id[PROFILE_PAGE_ID_BYTES];
    char name[PROFILE_LABEL_BYTES];
    uint16_t members;
} profile_group_t;

typedef struct {
    const char *id;
    const char *label;
    const char *icon;
    const char *target_label;
    uint32_t accent;
} cue_tile_t;

typedef struct {
    const char *id;
    const char *name;
    size_t count;
    cue_tile_t tiles[PROFILE_MAX_CUES];
} cue_page_t;

typedef struct {
    char id[PROFILE_CUE_ID_BYTES];
    char label[PROFILE_LABEL_BYTES];
    uint8_t visible;
} profile_cue_t;

typedef struct {
    char id[PROFILE_PAGE_ID_BYTES];
    char name[PROFILE_LABEL_BYTES];
    uint32_t cue_count;
    profile_cue_t cues[PROFILE_MAX_CUES];
} profile_page_t;

typedef struct {
    uint8_t slot;
    uint8_t mode;
    char mac[13];
    char file[PIXLITE_MEDIA_NAME_BYTES];
} profile_cue_playback_t;

/* Modes 0 and 1 preserve the historical single-byte repeat encoding. */
enum { PROFILE_CUE_FILE_ONCE, PROFILE_CUE_FILE_LOOP, PROFILE_CUE_LIVE, PROFILE_CUE_BLANK, PROFILE_CUE_COLOUR };
static inline const char *panel_profile_cue_kind(unsigned mode)
{
    return mode <= PROFILE_CUE_FILE_LOOP ? "file" : mode == PROFILE_CUE_LIVE ? "live" :
        mode == PROFILE_CUE_BLANK ? "blank" : mode == PROFILE_CUE_COLOUR ? "colour" : NULL;
}

enum { PROFILE_COLOUR_RAW, PROFILE_COLOUR_WARM_COOL };
typedef struct {
    char pixel_type[64];
    uint16_t values[5];
    uint8_t channels, white_mode, bits, reserved; /* Zero bits retains 8-bit colour. */
    uint16_t reserved_padding; /* Explicit zero bytes in persisted schema 17. */
    uint32_t rgb_level; /* Encoded normalized RGB-only dimmer; zero is full. */
} profile_cue_colour_t;

typedef struct {
    uint32_t accent;
    uint8_t icon;
    uint8_t fixed;
    /* Schema 18 reuses a zero byte. A stored zero preserves the review
     * behaviour of an existing signed bench profile after an update. */
    uint8_t immediate_touch, reserved;
} profile_cue_visual_t;

static inline const char *panel_profile_icon(unsigned icon)
{
    static const char *const names[] = {"play", "list", "stop", "arrow-right", "th-large", "server", "sliders-h", "cog"};
    return icon < sizeof(names) / sizeof(names[0]) ? names[icon] : NULL;
}

typedef struct {
    uint32_t schema_version;
    uint32_t revision;
    uint32_t home_page;
    uint32_t brightness;
    uint32_t page_count;
    profile_page_t pages[PROFILE_MAX_PAGES];
    uint32_t idle_minutes;
    uint8_t wake_enabled;
    char wake_title[PROFILE_WAKE_TITLE_BYTES];
    uint8_t power_page_enabled;
    uint8_t colour_page_enabled;
    uint32_t controller_count;
    profile_controller_t controllers[PROFILE_MAX_CONTROLLERS];
    uint32_t playback_count;
    profile_cue_playback_t playback[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    uint8_t white_orders[PROFILE_MAX_CONTROLLERS];
    profile_cue_visual_t visuals[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    profile_cue_colour_t colours[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    uint32_t group_count;
    profile_group_t groups[PROFILE_MAX_GROUPS];
    uint8_t cue_groups[PROFILE_MAX_PAGES * PROFILE_MAX_CUES]; /* Zero, or group index + 1. */
    uint8_t group_media[PROFILE_MAX_PAGES * PROFILE_MAX_CUES]; /* 0 scene, 1 playlist. */
    char group_files[PROFILE_MAX_PAGES * PROFILE_MAX_CUES][PROFILE_MAX_CONTROLLERS][PIXLITE_MEDIA_NAME_BYTES];
    /* Zero preserves factory orange; otherwise RGB + 1, including custom black. */
    uint32_t interface_accent;
    uint32_t language; /* 0 English (US), 1 French Beta, 2 Spanish Beta. */
    uint32_t colour_presets[3]; /* RGB + 1; zero preserves each factory preset. */
} panel_profile_t;

static inline uint32_t panel_profile_colour_preset(const panel_profile_t *profile, unsigned index)
{
    static const uint32_t defaults[3] = {0xFF0000, 0x00FF00, 0x0000FF};
    return index < 3 ? (profile->colour_presets[index] ? profile->colour_presets[index] - 1 : defaults[index]) : 0;
}

static inline uint32_t panel_profile_accent(const panel_profile_t *profile)
{ return profile->interface_accent ? profile->interface_accent - 1 : 0xF15A2C; }


static inline const profile_group_t *panel_profile_cue_group(const panel_profile_t *profile, size_t slot)
{
    if (slot >= PROFILE_MAX_PAGES * PROFILE_MAX_CUES || !profile->cue_groups[slot] ||
        profile->cue_groups[slot] > profile->group_count) return NULL;
    return &profile->groups[profile->cue_groups[slot] - 1];
}

static inline bool panel_profile_group_files_complete(const panel_profile_t *profile, size_t slot)
{
    const profile_group_t *group = panel_profile_cue_group(profile, slot);
    if (!group) return true;
    bool file_action = false;
    for (size_t binding = 0; binding < profile->playback_count; ++binding)
        if (profile->playback[binding].slot == slot) file_action = profile->playback[binding].mode <= PROFILE_CUE_FILE_LOOP;
    if (!file_action) return true;
    for (size_t member = 0; member < profile->controller_count; ++member)
        if ((group->members & (1u << member)) && !profile->group_files[slot][member][0]) return false;
    return true;
}

enum { PROFILE_WHITE_UNASSIGNED, PROFILE_WHITE_WARM_COOL, PROFILE_WHITE_COOL_WARM };
static inline const char *panel_profile_white_order(unsigned order)
{
    return order == PROFILE_WHITE_UNASSIGNED ? "unassigned" :
        order == PROFILE_WHITE_WARM_COOL ? "warm-cool" : order == PROFILE_WHITE_COOL_WARM ? "cool-warm" : NULL;
}

static inline bool panel_profile_valid_label(const char *label, size_t capacity)
{
    size_t length = 0;
    while (length < capacity && label[length] != '\0') {
        const unsigned char value = (unsigned char)label[length++];
        if (value < 32 || value > 126) return false;
    }
    return length != 0 && length < capacity && label[0] != ' ' && label[length - 1] != ' ';
}

static inline bool panel_profile_valid_colour(const profile_cue_colour_t *colour)
{
    if (!colour || !panel_profile_valid_label(colour->pixel_type, sizeof(colour->pixel_type)) ||
        colour->channels < 3 || colour->channels > 5 || colour->white_mode > PROFILE_COLOUR_WARM_COOL ||
        (colour->channels != 5 && colour->white_mode != PROFILE_COLOUR_RAW) || colour->reserved || colour->reserved_padding ||
        (colour->bits != 0 && colour->bits != 16) || colour->rgb_level > 65535) return false;
    for (size_t i = 0; i < 5; ++i) if (colour->values[i] > panel_colour_max(colour->bits) || (i >= colour->channels && colour->values[i])) return false;
    return true;
}

const cue_tile_t *panel_profile_find_cue(const char *id);
profile_cue_visual_t panel_profile_default_visual(const panel_profile_t *profile, size_t page, size_t cue);
static inline const profile_cue_playback_t *panel_profile_cue_playback(const panel_profile_t *profile, size_t page, size_t cue)
{
    const size_t slot = page * PROFILE_MAX_CUES + cue;
    for (size_t i = 0; i < profile->playback_count; ++i) {
        if (profile->playback[i].slot == slot) return &profile->playback[i];
    }
    return NULL;
}
esp_err_t panel_profile_start(void);
void panel_profile_snapshot(panel_profile_t *profile);
uint32_t panel_profile_revision(void);
uint32_t panel_profile_interface_accent(void);
esp_err_t panel_profile_save(panel_profile_t *profile);
