#include "panel_profile.h"
#include "pixlite_cues.h"
#include "panel_memory.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "esp_partition.h"
#include "ota_boot.h"
#ifdef CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT
#include "ota_release.h"
#endif

#include "cue_layout.h"

static panel_profile_t *active_profile;
static SemaphoreHandle_t profile_lock;
static SemaphoreHandle_t write_lock;
static nvs_handle_t store;
static bool writable;
static bool established;

typedef struct {
    uint32_t schema_version;
    uint32_t revision;
    uint32_t home_page;
    uint32_t brightness;
    struct {
        char name[PROFILE_LABEL_BYTES];
        char cues[PROFILE_MAX_CUES][PROFILE_LABEL_BYTES];
    } pages[PROFILE_MAX_PAGES];
} legacy_profile_t;

_Static_assert(sizeof(legacy_profile_t) == 1416, "Unexpected schema 1 NVS record size");
enum { PROFILE_V2_BYTES = offsetof(panel_profile_t, idle_minutes),
       PROFILE_V3_BYTES = offsetof(panel_profile_t, controller_count),
       PROFILE_V4_BYTES = offsetof(panel_profile_t, playback_count),
       PROFILE_V5_HEADER_BYTES = offsetof(panel_profile_t, playback) };
_Static_assert(PROFILE_V2_BYTES == 3252, "Unexpected schema 2 NVS record size");
_Static_assert(PROFILE_V3_BYTES == 3300, "Unexpected schema 3 NVS record size");
_Static_assert(PROFILE_V4_BYTES == 4792, "Unexpected schema 4 NVS record size");
_Static_assert(offsetof(panel_profile_t, power_page_enabled) == 3298, "Display flag must use prior padding");
_Static_assert(offsetof(panel_profile_t, colour_page_enabled) == 3299, "Colour flag must use prior padding");
_Static_assert(offsetof(panel_profile_t, white_orders) == 8588, "White roles must follow the historical bindings");
_Static_assert(sizeof(profile_cue_playback_t) == 79, "Unexpected playback binding size");
_Static_assert(sizeof(profile_cue_visual_t) == 8, "Unexpected cue appearance size");
_Static_assert(offsetof(panel_profile_t, visuals) == 8604, "Appearance must follow historical white roles");

typedef struct {char pixel_type[64];uint8_t values[5],channels,white_mode,reserved;} profile_colour_legacy_t;
_Static_assert(sizeof(profile_colour_legacy_t)==72,"Historical colour record changed");
_Static_assert(sizeof(profile_cue_colour_t)==84,"Unexpected precision colour size");
enum { PROFILE_COLOUR_GROWTH=PROFILE_MAX_PAGES*PROFILE_MAX_CUES*(sizeof(profile_cue_colour_t)-sizeof(profile_colour_legacy_t)) };
_Static_assert(offsetof(panel_profile_t, colours) == 8988, "Saved colours must follow historical appearance");
_Static_assert(offsetof(panel_profile_t, group_count) == 12444 + PROFILE_COLOUR_GROWTH, "Groups must follow the complete schema 11 record");
_Static_assert(sizeof(profile_group_t) == 92, "Unexpected saved group size");
enum { PROFILE_V9_SUFFIX_BYTES = offsetof(panel_profile_t, colours) - offsetof(panel_profile_t, white_orders),
       PROFILE_V11_SUFFIX_BYTES = offsetof(panel_profile_t, group_count) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V12_SUFFIX_BYTES = offsetof(panel_profile_t, cue_groups) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V13_SUFFIX_BYTES = offsetof(panel_profile_t, interface_accent) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V14_SUFFIX_BYTES = offsetof(panel_profile_t, language) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V15_SUFFIX_BYTES = offsetof(panel_profile_t, colour_presets) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V16_SUFFIX_BYTES = sizeof(panel_profile_t) - offsetof(panel_profile_t, white_orders) - PROFILE_COLOUR_GROWTH,
       PROFILE_V17_SUFFIX_BYTES = sizeof(panel_profile_t) - offsetof(panel_profile_t, white_orders) };

static size_t stored_size(const panel_profile_t *profile)
{
    return PROFILE_V5_HEADER_BYTES + profile->playback_count * sizeof(profile->playback[0]) +
        (profile->schema_version >= 17 ? PROFILE_V17_SUFFIX_BYTES : profile->schema_version >= 16 ? PROFILE_V16_SUFFIX_BYTES : profile->schema_version >= 15 ? PROFILE_V15_SUFFIX_BYTES : profile->schema_version >= 14 ? PROFILE_V14_SUFFIX_BYTES : profile->schema_version >= 13 ? PROFILE_V13_SUFFIX_BYTES : profile->schema_version >= 12 ? PROFILE_V12_SUFFIX_BYTES : profile->schema_version >= 11 ? PROFILE_V11_SUFFIX_BYTES : profile->schema_version >= 9 ? PROFILE_V9_SUFFIX_BYTES :
         profile->schema_version >= 8 ? sizeof(profile->white_orders) : 0);
}

static size_t default_page_count(void)
{
    return sizeof(cue_pages) / sizeof(cue_pages[0]);
}

const cue_tile_t *panel_profile_find_cue(const char *id)
{
    for (size_t i = 0; i < default_page_count(); ++i) {
        for (size_t j = 0; j < cue_pages[i].count; ++j) {
            const cue_tile_t *cue = &cue_pages[i].tiles[j];
            if (strcmp(cue->id, id) == 0) return cue;
        }
    }
    return NULL;
}

profile_cue_visual_t panel_profile_default_visual(const panel_profile_t *profile, size_t page, size_t cue)
{
    const cue_tile_t *tile = panel_profile_find_cue(profile->pages[page].cues[cue].id);
    const char *icon = tile ? tile->icon : "play";
    const profile_cue_playback_t *binding = panel_profile_cue_playback(profile, page, cue);
    if (!tile && binding) {
        const char *suffix = strrchr(binding->file, '.');
        if (suffix && !strcmp(suffix, ".pl")) icon = "list";
    }
    profile_cue_visual_t visual = {.accent = tile ? tile->accent : 0xF15A2C};
    visual.fixed = visual.accent != 0xF15A2C;
    while (panel_profile_icon(visual.icon) && strcmp(panel_profile_icon(visual.icon), icon)) ++visual.icon;
    if (!panel_profile_icon(visual.icon)) visual.icon = 0;
    return visual;
}

static bool valid_id(const char *id, size_t capacity)
{
    size_t length = strnlen(id, capacity);
    if (length == 0 || length == capacity) return false;
    for (size_t i = 0; i < length; ++i) {
        char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    return true;
}

static bool valid_controller(const profile_controller_t *controller)
{
    if (strnlen(controller->mac, sizeof(controller->mac)) != 12 ||
        strcmp(controller->mac, "000000000000") == 0 ||
        strchr("02468ACE", controller->mac[1]) == NULL ||
        strspn(controller->mac, "0123456789ABCDEF") != 12 ||
        !panel_profile_valid_label(controller->model, sizeof(controller->model))) return false;

    if (strnlen(controller->ip, sizeof(controller->ip)) == sizeof(controller->ip)) return false;
    const char *cursor = controller->ip;
    for (unsigned part = 0; part < 4; ++part) {
        if (*cursor < '0' || *cursor > '9' ||
            (*cursor == '0' && cursor[1] >= '0' && cursor[1] <= '9')) return false;
        unsigned octet = 0;
        while (*cursor >= '0' && *cursor <= '9') {
            octet = octet * 10 + (unsigned)(*cursor++ - '0');
            if (octet > 255) return false;
        }
        if (part == 0 && (octet == 0 || octet == 127 || octet >= 224)) return false;
        if (*cursor != (part == 3 ? '\0' : '.')) return false;
        if (part < 3) ++cursor;
    }
    return true;
}

static bool custom_cue_id(const char *id)
{
    return strlen(id) == 20 && strncmp(id, "cue-", 4) == 0 &&
        strspn(id + 4, "0123456789abcdef") == 16;
}

static bool valid_profile(const panel_profile_t *profile, uint32_t schema_version)
{
    if (profile->schema_version != schema_version || !profile->revision ||
        profile->page_count < 1 || profile->page_count > PROFILE_MAX_PAGES ||
        profile->home_page >= profile->page_count ||
        profile->brightness < 25 || profile->brightness > 100 ||
        (profile->idle_minutes != 0 && profile->idle_minutes != 1 &&
         profile->idle_minutes != 5 && profile->idle_minutes != 15) ||
        profile->wake_enabled > 1 || !panel_profile_valid_label(profile->wake_title, sizeof(profile->wake_title)) ||
        (schema_version >= 7 && profile->power_page_enabled > 1) ||
        (schema_version >= 8 && profile->colour_page_enabled > 1) ||
        (schema_version >= 14 && profile->interface_accent > 0x1000000) ||
        (schema_version >= 15 && profile->language > 2) ||
        profile->controller_count > PROFILE_MAX_CONTROLLERS ||
        profile->playback_count > PROFILE_MAX_PAGES * PROFILE_MAX_CUES) {
        return false;
    }
    for (unsigned i = 0; i < 3; ++i) if (profile->colour_presets[i] > 0x1000000) return false;
    for (size_t i = 0; i < profile->controller_count; ++i) {
        const profile_controller_t *controller = &profile->controllers[i];
        if (!valid_controller(controller)) return false;
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(controller->mac, profile->controllers[j].mac) == 0 ||
                strcmp(controller->ip, profile->controllers[j].ip) == 0) return false;
        }
    }
    if (schema_version >= 8) for (size_t i = 0; i < PROFILE_MAX_CONTROLLERS; ++i) {
        if (!panel_profile_white_order(profile->white_orders[i]) ||
            (i >= profile->controller_count && profile->white_orders[i] != PROFILE_WHITE_UNASSIGNED)) return false;
    }
    if (schema_version >= 12) {
        if (profile->group_count > PROFILE_MAX_GROUPS) return false;
        const uint32_t allowed = (1u << profile->controller_count) - 1u;
        for (size_t i = 0; i < profile->group_count; ++i) {
            const profile_group_t *group = &profile->groups[i];
            if (!valid_id(group->id, sizeof(group->id)) ||
                !panel_profile_valid_label(group->name, sizeof(group->name)) ||
                !group->members || (group->members & ~allowed)) return false;
            for (size_t j = 0; j < i; ++j)
                if (!strcmp(group->id, profile->groups[j].id)) return false;
        }
        for (size_t i = profile->group_count; i < PROFILE_MAX_GROUPS; ++i)
            if (memcmp(&profile->groups[i], &(profile_group_t){0}, sizeof(profile_group_t))) return false;
    }
    const char *seen_cues[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    size_t seen_count = 0;
    for (size_t i = 0; i < profile->page_count; i++) {
        const profile_page_t *page = &profile->pages[i];
        if (!valid_id(page->id, sizeof(page->id)) || !panel_profile_valid_label(page->name, sizeof(page->name)) ||
            page->cue_count > PROFILE_MAX_CUES || (schema_version >= 18 && seen_count + page->cue_count > PG_CUE_LIMIT)) {
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (strcmp(profile->pages[k].id, page->id) == 0) return false;
        }
        for (size_t j = 0; j < page->cue_count; j++) {
            const profile_cue_t *cue = &page->cues[j];
            if (!valid_id(cue->id, sizeof(cue->id)) || !panel_profile_valid_label(cue->label, sizeof(cue->label)) ||
                cue->visible > 1) return false;
            if (schema_version >= 9) {
                const profile_cue_visual_t *visual = &profile->visuals[i * PROFILE_MAX_CUES + j];
                if (!panel_profile_icon(visual->icon) || visual->fixed > 1 || visual->accent > 0xFFFFFF ||
                    visual->immediate_touch > (schema_version >= 18 ? 1 : 0) || visual->reserved) return false;
            }
            if (panel_profile_find_cue(cue->id) == NULL &&
                (schema_version < 6 || !custom_cue_id(cue->id) ||
                 panel_profile_cue_playback(profile, i, j) == NULL)) {
                return false;
            }
            for (size_t k = 0; k < seen_count; ++k) {
                if (strcmp(seen_cues[k], cue->id) == 0) return false;
            }
            seen_cues[seen_count++] = cue->id;
        }
    }
    bool colour_slots[PROFILE_MAX_PAGES * PROFILE_MAX_CUES] = {0};
    for (size_t i = 0; i < profile->playback_count; ++i) {
        const profile_cue_playback_t *binding = &profile->playback[i];
        const size_t page = binding->slot / PROFILE_MAX_CUES;
        const size_t cue = binding->slot % PROFILE_MAX_CUES;
        if (page >= profile->page_count || cue >= profile->pages[page].cue_count ||
            (i && binding->slot <= profile->playback[i - 1].slot) ||
            binding->mode > (schema_version >= 11 ? PROFILE_CUE_COLOUR : schema_version >= 10 ? PROFILE_CUE_BLANK : PROFILE_CUE_FILE_LOOP) ||
            (binding->mode <= PROFILE_CUE_FILE_LOOP ?
             (!(schema_version >= 13 && profile->cue_groups[binding->slot] && !binding->file[0]) && !pixlite_valid_media_name(binding->file)) :
             memcmp(binding->file, (char[PIXLITE_MEDIA_NAME_BYTES]){0}, sizeof(binding->file)) != 0) ||
            strnlen(binding->mac, sizeof(binding->mac)) != sizeof(binding->mac) - 1) return false;
        bool found = false;
        for (size_t j = 0; j < profile->controller_count; ++j) {
            if (strcmp(binding->mac, profile->controllers[j].mac) == 0) {
                found = true;
                break;
            }
        }
        if (!found) return false;
        if (binding->mode == PROFILE_CUE_COLOUR) {
            const profile_cue_colour_t *colour = &profile->colours[binding->slot];
            if (!panel_profile_valid_colour(colour) || (schema_version<17 && (colour->bits || colour->rgb_level))) return false;
            colour_slots[binding->slot] = true;
        }
    }
    if (schema_version >= 13) for (size_t slot = 0; slot < PROFILE_MAX_PAGES * PROFILE_MAX_CUES; ++slot) {
        const profile_group_t *group = panel_profile_cue_group(profile, slot);
        if (!profile->cue_groups[slot]) {
            if (profile->group_media[slot] || memcmp(profile->group_files[slot],
                (char[PROFILE_MAX_CONTROLLERS][PIXLITE_MEDIA_NAME_BYTES]){{0}}, sizeof(profile->group_files[slot]))) return false;
            continue;
        }
        const profile_cue_playback_t *binding = panel_profile_cue_playback(profile, slot / PROFILE_MAX_CUES, slot % PROFILE_MAX_CUES);
        if (!group || !binding || profile->group_media[slot] > 1 ||
            (binding->mode > PROFILE_CUE_FILE_LOOP && profile->group_media[slot])) return false;
        size_t first = 0;
        while (first < profile->controller_count && !(group->members & (1u << first))) ++first;
        if (first == profile->controller_count || strcmp(binding->mac, profile->controllers[first].mac)) return false;
        for (size_t member = 0; member < PROFILE_MAX_CONTROLLERS; ++member) {
            const char *file = profile->group_files[slot][member];
            const size_t length = strnlen(file, PIXLITE_MEDIA_NAME_BYTES);
            if (length == PIXLITE_MEDIA_NAME_BYTES) return false;
            for (size_t byte = length; byte < PIXLITE_MEDIA_NAME_BYTES; ++byte) if (file[byte]) return false;
            if (binding->mode > PROFILE_CUE_FILE_LOOP || !(group->members & (1u << member))) {
                if (length) return false;
            } else if (length && (!pixlite_valid_media_name(file) ||
                (profile->group_media[slot] ? strcmp(strrchr(file, '.'), ".pl") : strcmp(strrchr(file, '.'), ".scn")))) return false;
        }
        if (binding->mode <= PROFILE_CUE_FILE_LOOP &&
            memcmp(binding->file, profile->group_files[slot][first], sizeof(binding->file))) return false;
    }
    if (schema_version >= 11) for (size_t slot = 0; slot < PROFILE_MAX_PAGES * PROFILE_MAX_CUES; ++slot)
        if (!colour_slots[slot] && memcmp(&profile->colours[slot], &(profile_cue_colour_t){0}, sizeof(profile_cue_colour_t))) return false;
    return true;
}

static void default_display_extension(panel_profile_t *profile)
{
    profile->schema_version = PROFILE_SCHEMA_VERSION;
    profile->idle_minutes = initial_panel_idle_minutes;
    profile->wake_enabled = initial_panel_wake_enabled;
    profile->power_page_enabled = initial_panel_power_page_enabled;
    profile->colour_page_enabled = initial_panel_colour_page_enabled;
    snprintf(profile->wake_title, sizeof(profile->wake_title), "%s", initial_panel_wake_title);
}

static void default_profile(panel_profile_t *profile)
{
    memset(profile, 0, sizeof(*profile));
    default_display_extension(profile);
    profile->revision = 1;
    profile->brightness = initial_panel_brightness;
    profile->page_count = 1;
    profile_page_t *page = &profile->pages[0];
    snprintf(page->id, sizeof(page->id), "%s", cue_pages[initial_cue_page].id);
    snprintf(page->name, sizeof(page->name), "%s", cue_pages[initial_cue_page].name);
}

static esp_err_t migrate_visuals(panel_profile_t *profile)
{
    profile->schema_version = PROFILE_SCHEMA_VERSION;
    if (!valid_profile(profile, PROFILE_SCHEMA_VERSION)) return ESP_ERR_INVALID_STATE;
    for (size_t page = 0; page < profile->page_count; ++page)
        for (size_t cue = 0; cue < profile->pages[page].cue_count; ++cue)
            profile->visuals[page * PROFILE_MAX_CUES + cue] = panel_profile_default_visual(profile, page, cue);
    return valid_profile(profile, PROFILE_SCHEMA_VERSION) ? ESP_OK : ESP_ERR_INVALID_STATE;
}

/* Expand backwards after moving the tail, so schema 11-16 records remain intact. */
static void expand_legacy_colours(panel_profile_t *profile,size_t extension)
{
    const size_t front=offsetof(panel_profile_t,colours)-offsetof(panel_profile_t,white_orders);
    const size_t old_colours=sizeof(profile_colour_legacy_t)*PROFILE_MAX_PAGES*PROFILE_MAX_CUES;
    const size_t tail=extension-front-old_colours;
    unsigned char *colours=(unsigned char *)profile->colours;
    memmove(&profile->group_count,colours+old_colours,tail);
    for(int i=PROFILE_MAX_PAGES*PROFILE_MAX_CUES-1;i>=0;--i){
        profile_colour_legacy_t old;memcpy(&old,colours+i*sizeof(old),sizeof(old));
        profile_cue_colour_t value={0};memcpy(value.pixel_type,old.pixel_type,sizeof(value.pixel_type));
        for(unsigned channel=0;channel<5;++channel)value.values[channel]=old.values[channel];
        value.channels=old.channels;value.white_mode=old.white_mode;value.reserved=old.reserved;
        profile->colours[i]=value;
    }
}
static void pack_profile_suffix(unsigned char *output,const panel_profile_t *profile,unsigned schema,size_t bytes)
{
    const unsigned char *start=(const unsigned char *)profile+offsetof(panel_profile_t,white_orders);
    if(schema>=17 || schema<11){memcpy(output,start,bytes);return;}
    const size_t front=offsetof(panel_profile_t,colours)-offsetof(panel_profile_t,white_orders);
    memcpy(output,start,front);
    for(unsigned i=0;i<PROFILE_MAX_PAGES*PROFILE_MAX_CUES;++i){
        const profile_cue_colour_t *colour=&profile->colours[i];profile_colour_legacy_t old={0};
        memcpy(old.pixel_type,colour->pixel_type,sizeof(old.pixel_type));
        for(unsigned channel=0;channel<5;++channel)old.values[channel]=(uint8_t)colour->values[channel];
        old.channels=colour->channels;old.white_mode=colour->white_mode;old.reserved=colour->reserved;
        memcpy(output+front+i*sizeof(old),&old,sizeof(old));
    }
    const size_t old_colours=sizeof(profile_colour_legacy_t)*PROFILE_MAX_PAGES*PROFILE_MAX_CUES;
    memcpy(output+front+old_colours,&profile->group_count,bytes-front-old_colours);
}

static esp_err_t unpack_current_profile(panel_profile_t *profile, size_t size)
{
    const unsigned schema = profile->schema_version;
    if (size < PROFILE_V5_HEADER_BYTES || (schema != 9 && schema != 10 && schema != 11 && schema != 12 && schema != 13 && schema != 14 && schema != 15 && schema != 16 && schema != 17 && schema != PROFILE_SCHEMA_VERSION) ||
        profile->playback_count > PROFILE_MAX_PAGES * PROFILE_MAX_CUES || size != stored_size(profile)) return ESP_ERR_INVALID_STATE;
    const size_t extension = schema >= 17 ? PROFILE_V17_SUFFIX_BYTES : schema >= 16 ? PROFILE_V16_SUFFIX_BYTES : schema >= 15 ? PROFILE_V15_SUFFIX_BYTES : schema >= 14 ? PROFILE_V14_SUFFIX_BYTES : schema >= 13 ? PROFILE_V13_SUFFIX_BYTES : schema >= 12 ? PROFILE_V12_SUFFIX_BYTES : schema >= 11 ? PROFILE_V11_SUFFIX_BYTES : PROFILE_V9_SUFFIX_BYTES;
    const size_t suffix = size - extension;
    memmove((unsigned char *)profile + offsetof(panel_profile_t, white_orders),
        (unsigned char *)profile + suffix, extension);
    memset((unsigned char *)profile + suffix, 0, offsetof(panel_profile_t, white_orders) - suffix);
    if(schema>=11 && schema<17)expand_legacy_colours(profile,extension);
    if(schema<14)profile->interface_accent=0;
    if(schema<15)profile->language=0;
    if(schema<16)memset(profile->colour_presets,0,sizeof(profile->colour_presets));
    if (!valid_profile(profile, schema)) return ESP_ERR_INVALID_STATE;
    profile->schema_version = PROFILE_SCHEMA_VERSION;
    return ESP_OK;
}

static esp_err_t load_legacy_profile(nvs_handle_t source, panel_profile_t *profile)
{
    memset(profile, 0, sizeof(*profile));
    size_t size = sizeof(*profile);
    esp_err_t result = nvs_get_blob(source, "layout_v9", profile, &size);
    if (result == ESP_OK) return profile->schema_version == 9 ? unpack_current_profile(profile, size) : ESP_ERR_INVALID_STATE;
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = sizeof(*profile);
    result = nvs_get_blob(source, "layout_v8", profile, &size);
    if (result == ESP_OK) {
        if (size < PROFILE_V5_HEADER_BYTES || profile->schema_version != 8 ||
            profile->playback_count > PROFILE_MAX_PAGES * PROFILE_MAX_CUES || size != stored_size(profile)) return ESP_ERR_INVALID_STATE;
        /* The compact NVS record stores roles after the active bindings, not after unused RAM capacity. */
        const size_t roles = size - sizeof(profile->white_orders);
        memmove(profile->white_orders, (unsigned char *)profile + roles, sizeof(profile->white_orders));
        memset((unsigned char *)profile + roles, 0, offsetof(panel_profile_t, white_orders) - roles);
        if (!valid_profile(profile, 8)) return ESP_ERR_INVALID_STATE;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = sizeof(*profile);
    result = nvs_get_blob(source, "layout_v7", profile, &size);
    if (result == ESP_OK) {
        if (size < PROFILE_V5_HEADER_BYTES || !valid_profile(profile, 7) || size != stored_size(profile)) return ESP_ERR_INVALID_STATE;
        profile->schema_version = PROFILE_SCHEMA_VERSION;
        profile->colour_page_enabled = initial_panel_colour_page_enabled;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = sizeof(*profile);
    result = nvs_get_blob(source, "layout_v6", profile, &size);
    if (result == ESP_OK) {
        if (size < PROFILE_V5_HEADER_BYTES || !valid_profile(profile, 6) ||
            size != stored_size(profile)) return ESP_ERR_INVALID_STATE;
        profile->schema_version = PROFILE_SCHEMA_VERSION;
        profile->power_page_enabled = initial_panel_power_page_enabled;
        profile->colour_page_enabled = initial_panel_colour_page_enabled;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = sizeof(*profile);
    result = nvs_get_blob(source, "layout_v5", profile, &size);
    if (result == ESP_OK) {
        if (size < PROFILE_V5_HEADER_BYTES || !valid_profile(profile, 5) ||
            size != stored_size(profile)) return ESP_ERR_INVALID_STATE;
        profile->schema_version = PROFILE_SCHEMA_VERSION;
        profile->power_page_enabled = initial_panel_power_page_enabled;
        profile->colour_page_enabled = initial_panel_colour_page_enabled;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = PROFILE_V4_BYTES;
    result = nvs_get_blob(source, "layout_v4", profile, &size);
    if (result == ESP_OK) {
        if (size != PROFILE_V4_BYTES || profile->schema_version != 4) return ESP_ERR_INVALID_STATE;
        profile->schema_version = PROFILE_SCHEMA_VERSION;
        profile->power_page_enabled = initial_panel_power_page_enabled;
        profile->colour_page_enabled = initial_panel_colour_page_enabled;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = PROFILE_V3_BYTES;
    result = nvs_get_blob(source, "layout_v3", profile, &size);
    if (result == ESP_OK) {
        if (size != PROFILE_V3_BYTES || profile->schema_version != 3) return ESP_ERR_INVALID_STATE;
        profile->schema_version = PROFILE_SCHEMA_VERSION;
        profile->power_page_enabled = initial_panel_power_page_enabled;
        profile->colour_page_enabled = initial_panel_colour_page_enabled;
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size = PROFILE_V2_BYTES;
    result = nvs_get_blob(source, "layout_v2", profile, &size);
    if (result == ESP_OK) {
        if (size != PROFILE_V2_BYTES || profile->schema_version != 2) return ESP_ERR_INVALID_STATE;
        default_display_extension(profile);
        return migrate_visuals(profile);
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    legacy_profile_t legacy;
    size = sizeof(legacy);
    result = nvs_get_blob(source, "profile", &legacy, &size);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        default_profile(profile);
        return migrate_visuals(profile);
    }
    if (result != ESP_OK) return result;
    if (size != sizeof(legacy) || legacy.schema_version != 1) return ESP_ERR_INVALID_STATE;
    static const char *const page_ids[] = {"main", "late"};
    static const char *const cue_ids[][PROFILE_MAX_CUES] = {
        {"welcome", "evening", "facade-cue", "garden-cue", "blank", "live"},
        {"warm", "late-live"},
    };
    memset(profile, 0, sizeof(*profile));
    default_display_extension(profile);
    profile->page_count = sizeof(page_ids) / sizeof(page_ids[0]);
    profile->revision = legacy.revision;
    profile->home_page = legacy.home_page;
    profile->brightness = legacy.brightness;
    for (size_t i = 0; i < profile->page_count; ++i) {
        snprintf(profile->pages[i].id, sizeof(profile->pages[i].id), "%s", page_ids[i]);
        memcpy(profile->pages[i].name, legacy.pages[i].name, PROFILE_LABEL_BYTES);
        for (size_t j = 0; j < PROFILE_MAX_CUES && cue_ids[i][j] != NULL; ++j) {
            profile_cue_t *cue = &profile->pages[i].cues[j];
            snprintf(cue->id, sizeof(cue->id), "%s", cue_ids[i][j]);
            memcpy(cue->label, legacy.pages[i].cues[j], PROFILE_LABEL_BYTES);
            cue->visible = 1;
            profile->pages[i].cue_count++;
        }
    }
    /* Leave both previous records available to a rollback image. */
    return migrate_visuals(profile);
}

static esp_err_t load_profile(panel_profile_t *profile)
{
    memset(profile, 0, sizeof(*profile));
    uint8_t marker = 0;
    size_t marker_size = sizeof(marker);
    esp_err_t result = nvs_get_blob(store, "established", &marker, &marker_size);
    if (result == ESP_OK) {
        if (marker_size != 1 || marker != 1) return ESP_ERR_INVALID_STATE;
        established = true;
    } else if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    size_t size = sizeof(*profile);
    result = nvs_get_blob(store, "layout", profile, &size);
    if (result == ESP_OK) return established ? unpack_current_profile(profile, size) : ESP_ERR_INVALID_STATE;
    if (result != ESP_ERR_NVS_NOT_FOUND) return result;
    if (established) return ESP_ERR_INVALID_STATE;
    nvs_handle_t previous;
    result = nvs_open("advatek_profile", NVS_READONLY, &previous);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        default_profile(profile);
        return ESP_OK;
    }
    if (result != ESP_OK) return result;
    result = load_legacy_profile(previous, profile);
    nvs_close(previous);
    return result;
}

esp_err_t panel_profile_start(void)
{
    writable = false;
    established = false;
    if (!active_profile) active_profile = panel_memory_allocate(sizeof(*active_profile));
    if (!active_profile) return ESP_ERR_NO_MEM;
    default_profile(active_profile);
    profile_lock = xSemaphoreCreateMutex();
    write_lock = xSemaphoreCreateMutex();
    if (profile_lock == NULL || write_lock == NULL) {
        return ESP_ERR_NO_MEM;
    }
    const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "panel_cfg");
    if (!partition || partition->readonly || partition->address != 0xF24000 || partition->size != 0x40000) return ESP_ERR_INVALID_STATE;
    esp_err_t result = nvs_flash_init();
    if (result == ESP_OK) result = nvs_flash_init_partition("panel_cfg");
    if (result == ESP_OK) result = nvs_open_from_partition("panel_cfg", "advatek_profile", NVS_READWRITE, &store);
    if (result != ESP_OK) {
        return result;
    }
    panel_profile_t *saved = panel_memory_allocate(sizeof(*saved));
    if (saved == NULL) {nvs_close(store); return ESP_ERR_NO_MEM;}
    result = load_profile(saved);
    if (result == ESP_OK) {
        *active_profile = *saved;
        writable = true;
    } else nvs_close(store);
    free(saved);
    return result;
}

void panel_profile_snapshot(panel_profile_t *profile)
{
    if (!active_profile) { default_profile(profile); return; }
    if (profile_lock != NULL) {
        xSemaphoreTake(profile_lock, portMAX_DELAY);
    }
    *profile = *active_profile;
    if (profile_lock != NULL) {
        xSemaphoreGive(profile_lock);
    }
}

uint32_t panel_profile_revision(void)
{
    if (profile_lock == NULL) return 0;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const uint32_t revision = active_profile->revision;
    xSemaphoreGive(profile_lock);
    return revision;
}

uint32_t panel_profile_interface_accent(void)
{
    if(!profile_lock || !active_profile)return 0xF15A2C;
    xSemaphoreTake(profile_lock,portMAX_DELAY);
    const uint32_t rgb=panel_profile_accent(active_profile);
    xSemaphoreGive(profile_lock);
    return rgb;
}

esp_err_t panel_profile_save(panel_profile_t *profile)
{
    if (write_lock == NULL) return ESP_ERR_INVALID_STATE;
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
#endif
    if (!valid_profile(profile, PROFILE_SCHEMA_VERSION)) {
        return ESP_ERR_INVALID_ARG;
    }
    /* Serialize revision checks and durable writes. Readers never wait for flash. */
    xSemaphoreTake(write_lock, portMAX_DELAY);
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (!writable) goto done;
    const uint32_t revision = panel_profile_revision();
    if (revision != profile->revision || revision == UINT32_MAX) {
        result = ESP_ERR_INVALID_VERSION;
        goto done;
    }
    unsigned encoding = PROFILE_SCHEMA_VERSION;
#ifdef CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT
    const unsigned ceiling = ota_release_profile_ceiling();
    unsigned required = 11;
    if (profile->group_count) required = 12;
    for (size_t slot = 0; slot < PROFILE_MAX_PAGES * PROFILE_MAX_CUES; ++slot)
        if (profile->cue_groups[slot]) required = 13;
    if (profile->interface_accent) required = 14;
    if (profile->language) required = 15;
    for (unsigned i = 0; i < 3; ++i) if (profile->colour_presets[i]) required = 16;
    for(unsigned i=0;i<PROFILE_MAX_PAGES*PROFILE_MAX_CUES;++i)if(profile->colours[i].bits || profile->colours[i].rgb_level)required=17;
    // An older fallback rejects the non-zero byte. Refuse the save before
    // writing flash until both slots understand the touch policy.
    for (size_t i = 0; i < PROFILE_MAX_PAGES * PROFILE_MAX_CUES; ++i)
        if (profile->visuals[i].immediate_touch) required = 18;
    if (ceiling < required) { result = ESP_ERR_NOT_SUPPORTED; goto done; }
    encoding = ceiling;
#endif
    const size_t extension = encoding >= 17 ? PROFILE_V17_SUFFIX_BYTES : encoding >= 16 ? PROFILE_V16_SUFFIX_BYTES : encoding >= 15 ? PROFILE_V15_SUFFIX_BYTES : encoding >= 14 ? PROFILE_V14_SUFFIX_BYTES : encoding >= 13 ? PROFILE_V13_SUFFIX_BYTES :
        encoding >= 12 ? PROFILE_V12_SUFFIX_BYTES : PROFILE_V11_SUFFIX_BYTES;
    const size_t roles = PROFILE_V5_HEADER_BYTES + profile->playback_count * sizeof(profile->playback[0]);
    const size_t bytes = roles + extension;
    unsigned char *packed = panel_memory_allocate(bytes);
    if (!packed) { result = ESP_ERR_NO_MEM; goto done; }
    if (!established) {
        const uint8_t marker = 1;
        result = nvs_set_blob(store, "established", &marker, sizeof(marker));
        if (result == ESP_OK) result = nvs_commit(store);
        if (result != ESP_OK) {free(packed); writable = false; goto done;}
        established = true;
    }
    profile->revision++;
    memcpy(packed, profile, roles);
    memcpy(packed, &encoding, sizeof(profile->schema_version));
    pack_profile_suffix(packed+roles,profile,encoding,extension);
    result = nvs_set_blob(store, "layout", packed, bytes);
    free(packed);
    if (result == ESP_OK) {
        result = nvs_commit(store);
    }
    if (result == ESP_OK) {
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        *active_profile = *profile;
        xSemaphoreGive(profile_lock);
    } else {
        /* Preserve the current view and require diagnosis before another write. */
        writable = false;
    }
done:
    xSemaphoreGive(write_lock);
    return result;
}
