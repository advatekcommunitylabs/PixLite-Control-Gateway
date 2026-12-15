#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../main/panel_profile.h"
#define CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE 1
static bool boot_valid = true;
bool ota_boot_profile_write_allowed(void) {return boot_valid;}
#define CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT 1
static unsigned recovery_ceiling = PROFILE_SCHEMA_VERSION;
unsigned ota_release_profile_ceiling(void) { return recovery_ceiling; }

typedef struct { uint32_t address, size; bool readonly; } esp_partition_t;
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS };
static esp_partition_t fixture_partition = {.address = 0xF24000, .size = 0x40000};
static bool partition_present = true;
static esp_err_t partition_init_result = ESP_OK, current_read_result = ESP_OK, legacy_open_result = ESP_OK;
static unsigned legacy_reads, legacy_opens, legacy_closes, current_closes;
const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label) {
    assert(type == ESP_PARTITION_TYPE_DATA && subtype == ESP_PARTITION_SUBTYPE_DATA_NVS && !strcmp(label, "panel_cfg"));
    return partition_present ? &fixture_partition : NULL;
}

static size_t bounded_length(const char *text, size_t limit)
{
    size_t length = 0;
    while (length < limit && text[length] != '\0') ++length;
    return length;
}
#define strnlen bounded_length
#ifdef __TINYC__
#define _Static_assert(condition, message) typedef char layout_size_check[(condition) ? 1 : -1]
#endif
#include "../../main/panel_profile.c"
/* Keep the existing value-based storage assertions over the actual owned profile. */
#define active (*active_profile)

static int mutex, writer;
static legacy_profile_t legacy;
static panel_profile_t committed, pending;
static size_t committed_size, pending_size;
static unsigned char legacy_v2[PROFILE_V2_BYTES];
static unsigned char legacy_v3[PROFILE_V3_BYTES];
static unsigned char legacy_v4[PROFILE_V4_BYTES];
static panel_profile_t legacy_v5;
static panel_profile_t legacy_v6, legacy_v7;
static unsigned char legacy_v8[sizeof(panel_profile_t)];
static size_t legacy_v8_size;
static bool has_v8;
static unsigned char legacy_v9[sizeof(panel_profile_t)];
static size_t legacy_v9_size;
static bool has_v9, fail_set, failure_persists;
static bool has_established, pending_marker;
static unsigned char marker_value = 1;
static size_t marker_bytes = 1, marker_writes;
static esp_err_t marker_read_result = ESP_OK;
static bool has_legacy, has_v2, has_v3, has_v4, has_v5, has_v6, has_v7, has_committed, fail_commit;
static size_t writes;

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &mutex != profile_lock ? &mutex : &writer; }
void xSemaphoreTake(SemaphoreHandle_t lock, int timeout) { (void)timeout; assert((*lock)++ == 0); }
void xSemaphoreGive(SemaphoreHandle_t lock) { assert((*lock)-- == 1); }
esp_err_t nvs_flash_init(void) { return ESP_OK; }
esp_err_t nvs_flash_init_partition(const char *partition) {
    assert(!strcmp(partition, "panel_cfg")); return partition_init_result;
}
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle)
{
    assert(strcmp(name, "advatek_profile") == 0 && mode == NVS_READONLY);
    ++legacy_opens;
    *handle = 1;
    return legacy_open_result;
}
esp_err_t nvs_open_from_partition(const char *partition, const char *name, int mode, nvs_handle_t *handle) {
    assert(!strcmp(partition, "panel_cfg") && !strcmp(name, "advatek_profile") && mode == NVS_READWRITE);
    *handle = 2; return ESP_OK;
}
void nvs_close(nvs_handle_t handle) {
    assert(handle == 1 || handle == 2);
    if (handle == 1) ++legacy_closes; else ++current_closes;
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *size)
{
    assert(handle == 1 || handle == 2);
    const void *data;
    size_t bytes;
    if (handle == 2) {
        if (!strcmp(key, "established")) {
            if (marker_read_result != ESP_OK) return marker_read_result;
            if (!has_established) return ESP_ERR_NVS_NOT_FOUND;
            assert(*size >= marker_bytes);
            memcpy(out, &marker_value, marker_bytes);
            *size = marker_bytes;
            return ESP_OK;
        }
        assert(!strcmp(key, "layout"));
        if (current_read_result != ESP_OK) return current_read_result;
        if (!has_committed) return ESP_ERR_NVS_NOT_FOUND;
        data = &committed;
        bytes = committed_size;
    } else if (strcmp(key, "layout_v9") == 0) {
        ++legacy_reads;
        if (!has_v9) return ESP_ERR_NVS_NOT_FOUND;
        data = legacy_v9;
        bytes = legacy_v9_size;
    } else if (strcmp(key, "layout_v8") == 0) {
        if (!has_v8) return ESP_ERR_NVS_NOT_FOUND;
        data = legacy_v8;
        bytes = legacy_v8_size;
    } else if (strcmp(key, "layout_v7") == 0) {
        if (!has_v7) return ESP_ERR_NVS_NOT_FOUND;
        data = &legacy_v7;
        bytes = stored_size(&legacy_v7);
    } else if (strcmp(key, "layout_v6") == 0) {
        if (!has_v6) return ESP_ERR_NVS_NOT_FOUND;
        data = &legacy_v6;
        bytes = stored_size(&legacy_v6);
    } else if (strcmp(key, "layout_v5") == 0) {
        if (!has_v5) return ESP_ERR_NVS_NOT_FOUND;
        data = &legacy_v5;
        bytes = stored_size(&legacy_v5);
    } else if (strcmp(key, "layout_v4") == 0) {
        if (!has_v4) return ESP_ERR_NVS_NOT_FOUND;
        data = legacy_v4;
        bytes = sizeof(legacy_v4);
    } else if (strcmp(key, "layout_v3") == 0) {
        if (!has_v3) return ESP_ERR_NVS_NOT_FOUND;
        data = legacy_v3;
        bytes = sizeof(legacy_v3);
    } else if (strcmp(key, "layout_v2") == 0) {
        if (!has_v2) return ESP_ERR_NVS_NOT_FOUND;
        data = legacy_v2;
        bytes = sizeof(legacy_v2);
    } else {
        assert(strcmp(key, "profile") == 0);
        if (!has_legacy) return ESP_ERR_NVS_NOT_FOUND;
        data = &legacy;
        bytes = sizeof(legacy);
    }
    assert(*size >= bytes);
    memcpy(out, data, bytes);
    *size = bytes;
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t size)
{
    assert(handle == 2);
    if (fail_set) return ESP_FAIL;
    if (!strcmp(key, "established")) {
        assert(size == 1 && *(const unsigned char *)data == 1 && !pending_size);
        pending_marker = true;
        ++marker_writes;
        return ESP_OK;
    }
    assert(strcmp(key, "layout") == 0 && size == stored_size(data) && !pending_marker);
    memset(&pending, 0, sizeof(pending));
    memcpy(&pending, data, size);
    pending_size = size;
    ++writes;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle)
{
    assert(handle == 2 && writer == 1 && mutex == 0);
    if (fail_commit && !failure_persists) return ESP_FAIL;
    if (pending_marker) {
        has_established = true;
        pending_marker = false;
    } else {
        assert(pending_size);
        committed = pending;
        committed_size = pending_size;
        pending_size = 0;
        has_committed = true;
    }
    return fail_commit ? ESP_FAIL : ESP_OK;
}

static esp_err_t boot(void)
{
    pending_marker = false;
    pending_size = 0;
    writable = false;
    profile_lock = NULL;
    write_lock = NULL;
    return panel_profile_start();
}

static void export_maximum_records(const char *directory, const panel_profile_t *maximum)
{
    for (unsigned schema = 7; schema <= PROFILE_SCHEMA_VERSION; ++schema) {
        static panel_profile_t profile; profile = *maximum;
        profile.schema_version = schema;
        assert(valid_profile(&profile, schema));
        const size_t size = stored_size(&profile);
        const size_t trailer = schema >= 17 ? PROFILE_V17_SUFFIX_BYTES : schema >= 16 ? PROFILE_V16_SUFFIX_BYTES : schema >= 15 ? PROFILE_V15_SUFFIX_BYTES : schema >= 14 ? PROFILE_V14_SUFFIX_BYTES : schema >= 13 ? PROFILE_V13_SUFFIX_BYTES : schema >= 12 ? PROFILE_V12_SUFFIX_BYTES : schema >= 11 ? PROFILE_V11_SUFFIX_BYTES : schema >= 9 ? PROFILE_V9_SUFFIX_BYTES : schema == 8 ? sizeof(profile.white_orders) : 0;
        unsigned char bytes[sizeof(profile)];
        memcpy(bytes, &profile, size - trailer);
        if (trailer) pack_profile_suffix(bytes+size-trailer,&profile,schema,trailer);
        if (schema == PROFILE_SCHEMA_VERSION) assert(size == committed_size && !memcmp(bytes, &committed, size));
        char path[4096];
        const int length = snprintf(path, sizeof(path), "%s/layout_v%u.bin", directory, schema);
        assert(length > 0 && (size_t)length < sizeof(path));
        FILE *output = fopen(path, "wb");
        assert(output && fwrite(bytes, 1, size, output) == size && fclose(output) == 0);
    }
}

int main(int argc, char **argv)
{
    assert(argc == 1 || argc == 2);
    assert(boot() == ESP_OK);
    assert(active.revision == 1 && active.page_count == 1 && writes == 0);
    assert(active.controller_count == 0 && active.pages[0].cue_count == 0 && active.power_page_enabled);
    legacy.schema_version = 1;
    legacy.revision = 6;
    legacy.home_page = 1;
    legacy.brightness = 74;
    for (size_t i = 0; i < default_page_count(); ++i) {
        strcpy(legacy.pages[i].name, cue_pages[i].name);
        for (size_t j = 0; j < cue_pages[i].count; ++j) {
            strcpy(legacy.pages[i].cues[j], cue_pages[i].tiles[j].label);
        }
    }
    strcpy(legacy.pages[0].cues[0], "Legacy welcome");
    legacy_profile_t original = legacy;
    has_legacy = true;
    assert(boot() == ESP_OK);
    assert(active.schema_version == PROFILE_SCHEMA_VERSION && active.revision == 6 && active.home_page == 1 && active.brightness == 74);
    assert(strcmp(active.pages[0].cues[0].id, "welcome") == 0);
    assert(strcmp(active.pages[0].cues[0].label, "Legacy welcome") == 0);
    assert(writes == 0);

    static panel_profile_t previous; previous = active;
    previous.schema_version = 2;
    previous.revision = 8;
    memcpy(legacy_v2, &previous, sizeof(legacy_v2));
    has_v2 = true;
    legacy_v2[0] = 3;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && writes == 0);
    memcpy(legacy_v2, &previous, sizeof(legacy_v2));
    const uint32_t invalid_pages = PROFILE_MAX_PAGES + 1;
    memcpy(legacy_v2 + offsetof(panel_profile_t, page_count), &invalid_pages, sizeof(invalid_pages));
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && writes == 0);
    memcpy(legacy_v2, &previous, sizeof(legacy_v2));
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && active.revision == 8);
    assert(active.idle_minutes == 5 && active.wake_enabled && strcmp(active.wake_title, "Touch to wake") == 0);
    assert(writes == 0);

    static panel_profile_t previous_v3; previous_v3 = active;
    previous_v3.schema_version = 3;
    previous_v3.idle_minutes = 1;
    memcpy(legacy_v3, &previous_v3, sizeof(legacy_v3));
    has_v3 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && active.idle_minutes == 1);
    assert(active.controller_count == 0 && writes == 0);
    static panel_profile_t previous_v4; previous_v4 = active;
    previous_v4.schema_version = 4;
    memcpy(legacy_v4, &previous_v4, sizeof(legacy_v4));
    has_v4 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && active.playback_count == 0 && writes == 0);
    legacy_v5 = active;
    legacy_v5.schema_version = 5;
    legacy_v5.controller_count = 1;
    legacy_v5.controllers[0] = (profile_controller_t){
        .mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "PixLite A4-S Mk3",
    };
    legacy_v5.playback_count = 1;
    legacy_v5.playback[0] = (profile_cue_playback_t){
        .slot = 0, .mode = 0, .mac = "02ABCDEF0001", .file = "Welcome.scn",
    };
    static panel_profile_t original_v5; original_v5 = legacy_v5;
    has_v5 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && writes == 0);
    assert(strcmp(active.playback[0].file, "Welcome.scn") == 0);

    static panel_profile_t edited; edited = active;
    edited.idle_minutes = 15;
    edited.wake_enabled = 0;
    strcpy(edited.wake_title, "Wake the venue controls");
    edited.page_count = 3;
    edited.home_page = 2;
    strcpy(edited.pages[2].id, "extra");
    strcpy(edited.pages[2].name, "Extra page");
    edited.pages[2].cue_count = 1;
    edited.pages[2].cues[0] = edited.pages[0].cues[0];
    strcpy(edited.pages[2].cues[0].id, "cue-0123456789abcdef");
    edited.pages[2].cues[0].visible = 0;
    edited.pages[0].cues[0] = edited.pages[0].cues[--edited.pages[0].cue_count];
    edited.controller_count = 1;
    edited.controllers[0] = (profile_controller_t){
        .mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "PixLite A4-S Mk3",
    };
    edited.playback_count = 1;
    edited.playback[0] = (profile_cue_playback_t){
        .slot = 2 * PROFILE_MAX_CUES, .mode = 1, .mac = "02ABCDEF0001", .file = "Evening.pl",
    };
    legacy_v6 = edited;
    legacy_v6.schema_version = 6;
    legacy_v6.power_page_enabled = 255; /* Padding in the historical schema. */
    static panel_profile_t original_v6; original_v6 = legacy_v6;
    has_v6 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && active.power_page_enabled && writes == 0);
    assert(strcmp(active.pages[2].cues[0].id, "cue-0123456789abcdef") == 0);
    assert(strcmp(active.playback[0].file, "Evening.pl") == 0);
    legacy_v7 = active;
    legacy_v7.schema_version = 7;
    legacy_v7.power_page_enabled = 0;
    legacy_v7.colour_page_enabled = 255; /* Historical padding is not a setting. */
    static panel_profile_t original_v7; original_v7 = legacy_v7;
    has_v7 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && active.colour_page_enabled && !active.power_page_enabled && !writes);
    assert(active.white_orders[0] == PROFILE_WHITE_UNASSIGNED);
    assert(!memcmp(&legacy_v7, &original_v7, sizeof(legacy_v7)));
    static panel_profile_t old_v8; old_v8 = active;
    old_v8.schema_version = 8;
    old_v8.white_orders[0] = PROFILE_WHITE_COOL_WARM;
    legacy_v8_size = stored_size(&old_v8);
    const size_t roles_v8 = legacy_v8_size - sizeof(old_v8.white_orders);
    memcpy(legacy_v8, &old_v8, roles_v8);
    memcpy(legacy_v8 + roles_v8, old_v8.white_orders, sizeof(old_v8.white_orders));
    unsigned char original_v8[sizeof(legacy_v8)];
    memcpy(original_v8, legacy_v8, sizeof(legacy_v8));
    has_v8 = true;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && !writes);
    assert(active.white_orders[0] == PROFILE_WHITE_COOL_WARM);
    assert(active.visuals[2 * PROFILE_MAX_CUES].icon == 1);
    assert(active.visuals[2 * PROFILE_MAX_CUES].accent == 0xF15A2C);
    assert(!memcmp(original_v8, legacy_v8, sizeof(legacy_v8)));
    edited = active;
    edited.visuals[2 * PROFILE_MAX_CUES] = (profile_cue_visual_t){.icon = 7, .fixed = 1, .accent = 0x1234AB};
    edited.colour_page_enabled = 0;
    edited.white_orders[0] = PROFILE_WHITE_COOL_WARM;
    edited.power_page_enabled = 0;
    assert(panel_profile_save(&edited) == ESP_OK);
    assert(writes == 1 && edited.revision == 9 && memcmp(&legacy, &original, sizeof(legacy)) == 0);
    assert(memcmp(legacy_v2, &previous, sizeof(legacy_v2)) == 0);
    assert(memcmp(legacy_v3, &previous_v3, sizeof(legacy_v3)) == 0);
    assert(memcmp(legacy_v4, &previous_v4, sizeof(legacy_v4)) == 0);
    assert(memcmp(&legacy_v5, &original_v5, sizeof(legacy_v5)) == 0);
    assert(memcmp(&legacy_v6, &original_v6, sizeof(legacy_v6)) == 0);
    assert(boot() == ESP_OK);
    assert(memcmp(&active, &edited, sizeof(active)) == 0);
    assert(committed_size == PROFILE_V5_HEADER_BYTES + sizeof(profile_cue_playback_t) + PROFILE_V17_SUFFIX_BYTES);
    assert(panel_profile_cue_playback(&active, 2, 0) == &active.playback[0]);
    assert(panel_profile_cue_playback(&active, 0, 0) == NULL);

    assert(active.visuals[2 * PROFILE_MAX_CUES].icon == 7 && active.visuals[2 * PROFILE_MAX_CUES].accent == 0x1234AB);
    static panel_profile_t bad; bad = active;
    bad.visuals[0].icon = 8;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.visuals[0].fixed = 2;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.visuals[0].accent = 0x1000000;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.visuals[0].reserved = 1;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.colour_page_enabled = 2;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.white_orders[0] = 3;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.white_orders[1] = PROFILE_WHITE_WARM_COOL; /* No corresponding controller. */
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.power_page_enabled = 2;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.playback_count = 0;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.controller_count = 0;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    strcpy(bad.playback[0].file, "../Evening.pl");
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.playback[0].slot++;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.pages[0].cues[0] = bad.pages[2].cues[0];
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    strcpy(bad.pages[2].cues[0].id, "unknown");
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.idle_minutes = 2;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.controller_count = 2;
    bad.controllers[1] = bad.controllers[0];
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    strcpy(bad.controllers[1].mac, "02ABCDEF0002");
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    strcpy(bad.controllers[1].ip, "192.0.2.045");
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    strcpy(bad.controllers[1].ip, "192.0.2.45");
    strcpy(bad.controllers[1].mac, "03ABCDEF0002");
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_ARG);
    bad = active;
    bad.revision--;
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_VERSION);
    assert(writes == 1);
    static panel_profile_t other_surface; other_surface = active;
    other_surface.brightness = 62;
    assert(panel_profile_save(&other_surface) == ESP_OK && writes == 2);
    static panel_profile_t stale_surface; stale_surface = edited;
    stale_surface.brightness = 97;
    assert(panel_profile_save(&stale_surface) == ESP_ERR_INVALID_VERSION && writes == 2);
    assert(active.brightness == 62);
    bad = active;
    bad.brightness = 90;
    fail_commit = true;
    assert(panel_profile_save(&bad) == ESP_FAIL);
    assert(memcmp(&active, &other_surface, sizeof(active)) == 0);
    assert(panel_profile_save(&bad) == ESP_ERR_INVALID_STATE);
    assert(boot() == ESP_OK && active.brightness == 62);
    committed.power_page_enabled = 2;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    committed.power_page_enabled = 0;
    committed.page_count = 0;
    assert(boot() == ESP_ERR_INVALID_STATE);
    assert(!writable);
    has_established = has_committed = has_v7 = has_v6 = has_v5 = has_v4 = has_v3 = has_v2 = has_legacy = false;
    fail_commit = false;
    assert(boot() == ESP_OK);
    static panel_profile_t maximum; maximum = active;
    maximum.controller_count = PROFILE_MAX_CONTROLLERS;
    for (size_t i = 0; i < PROFILE_MAX_CONTROLLERS; ++i) {
        snprintf(maximum.controllers[i].mac, sizeof(maximum.controllers[i].mac), "02ABCDEF%04u", (unsigned)i + 1);
        snprintf(maximum.controllers[i].ip, sizeof(maximum.controllers[i].ip), "192.0.2.%u", (unsigned)i + 44);
        strcpy(maximum.controllers[i].model, "PixLite Mk3");
        maximum.white_orders[i] = i % 3;
    }
    maximum.page_count = PROFILE_MAX_PAGES;
    maximum.playback_count = PROFILE_MAX_PAGES * PROFILE_MAX_CUES;
    for (size_t page = 0; page < PROFILE_MAX_PAGES; ++page) {
        snprintf(maximum.pages[page].id, sizeof(maximum.pages[page].id), "page%u", (unsigned)page);
        strcpy(maximum.pages[page].name, "Venue page");
        maximum.pages[page].cue_count = PROFILE_MAX_CUES;
        for (size_t cue = 0; cue < PROFILE_MAX_CUES; ++cue) {
            const size_t slot = page * PROFILE_MAX_CUES + cue;
            profile_cue_t *item = &maximum.pages[page].cues[cue];
            snprintf(item->id, sizeof(item->id), "cue-00000000%08x", (unsigned)slot);
            strcpy(item->label, "Venue cue");
            item->visible = 1;
            maximum.playback[slot] = (profile_cue_playback_t){.slot = slot, .file = "Venue.scn"};
            strcpy(maximum.playback[slot].mac, maximum.controllers[slot % PROFILE_MAX_CONTROLLERS].mac);
        }
    }
    maximum.group_count = PROFILE_MAX_GROUPS;
    for (size_t i = 0; i < maximum.group_count; ++i) {
        snprintf(maximum.groups[i].id, sizeof(maximum.groups[i].id), "group_%u", (unsigned)i);
        snprintf(maximum.groups[i].name, sizeof(maximum.groups[i].name), "Group %u", (unsigned)i);
        maximum.groups[i].members = 0xffff;
    }
    const size_t before_limit = writes;
    for (size_t page = 0; page < PROFILE_MAX_PAGES; ++page)
        maximum.pages[page].cue_count = page < 5 ? 6 : page == 5 ? 3 : 0;
    maximum.playback_count = PG_CUE_LIMIT + 1;
    assert(panel_profile_save(&maximum) == ESP_ERR_INVALID_ARG && writes == before_limit);
    maximum.pages[5].cue_count = 2;
    maximum.playback_count = PG_CUE_LIMIT;
    memset(&maximum.playback[PG_CUE_LIMIT], 0, sizeof(maximum.playback) - PG_CUE_LIMIT * sizeof(maximum.playback[0]));
    maximum.visuals[0].immediate_touch = 1;
    recovery_ceiling = 17;
    assert(panel_profile_save(&maximum) == ESP_ERR_NOT_SUPPORTED && writes == before_limit);
    recovery_ceiling = PROFILE_SCHEMA_VERSION;
    assert(panel_profile_save(&maximum) == ESP_OK && boot() == ESP_OK);
    assert(active.visuals[0].immediate_touch == 1 && !active.visuals[1].immediate_touch);
    assert(!memcmp(&active, &maximum, sizeof(maximum)));
    assert(committed_size == stored_size(&maximum));
    if (argc == 2) export_maximum_records(argv[1], &maximum);
    unsigned char *role_tail = (unsigned char *)&committed + committed_size - PROFILE_V17_SUFFIX_BYTES;
    role_tail[0] = 3;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    role_tail[0] = PROFILE_WHITE_UNASSIGNED;
    --committed_size;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    ++committed_size;
    assert(boot() == ESP_OK);
    static panel_profile_t empty; empty = active;
    empty.playback_count = 0;
    empty.controller_count = 0;
    empty.group_count = 0;
    memset(empty.groups, 0, sizeof(empty.groups));
    memset(empty.playback, 0, sizeof(empty.playback));
    memset(empty.white_orders, 0, sizeof(empty.white_orders));
    for (size_t i = 0; i < empty.page_count; ++i) {
        empty.pages[i].cue_count = 0;
        memset(empty.pages[i].cues, 0, sizeof(empty.pages[i].cues));
    }
    assert(panel_profile_save(&empty) == ESP_OK && boot() == ESP_OK);
    assert(!memcmp(&active, &empty, sizeof(empty)));
    assert(committed_size == PROFILE_V5_HEADER_BYTES + PROFILE_V17_SUFFIX_BYTES);
    const unsigned opens_before_current = legacy_opens;
    boot_valid = false;
    const size_t writes_before_trial = writes;
    static panel_profile_t trial; trial = active;
    trial.brightness = 58;
    assert(panel_profile_save(&trial) == ESP_ERR_INVALID_STATE && writes == writes_before_trial);
    boot_valid = true;
    assert(boot() == ESP_OK && !active.controller_count && !active.pages[0].cue_count);
    assert(legacy_opens == opens_before_current); /* An intentional empty profile wins over old settings. */
    committed.schema_version = PROFILE_SCHEMA_VERSION + 1;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_current);
    committed.schema_version = PROFILE_SCHEMA_VERSION;
    current_read_result = ESP_FAIL;
    assert(boot() == ESP_FAIL && !writable && legacy_opens == opens_before_current);
    current_read_result = ESP_OK;
    has_committed = false;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_current);
    has_committed = true;
    has_established = false;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_current);
    has_established = true;
    marker_value = 2;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_current);
    marker_value = 1;
    marker_bytes = 0;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_current);
    marker_bytes = 1;
    marker_read_result = ESP_FAIL;
    assert(boot() == ESP_FAIL && !writable && legacy_opens == opens_before_current);
    marker_read_result = ESP_OK;
    partition_present = false;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    partition_present = true;
    fixture_partition.readonly = true;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    fixture_partition.readonly = false;
    ++fixture_partition.address;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    --fixture_partition.address;
    fixture_partition.size -= 4096;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    fixture_partition.size += 4096;
    partition_init_result = ESP_FAIL;
    assert(boot() == ESP_FAIL && !writable && legacy_opens == opens_before_current);
    partition_init_result = ESP_OK;
    static panel_profile_t old_profile; old_profile = active;
    old_profile.schema_version = 9;
    legacy_v9_size = stored_size(&old_profile);
    const size_t legacy_prefix = legacy_v9_size - PROFILE_V9_SUFFIX_BYTES;
    memcpy(legacy_v9, &old_profile, legacy_prefix);
    memcpy(legacy_v9 + legacy_prefix, (unsigned char *)&old_profile + offsetof(panel_profile_t, white_orders), PROFILE_V9_SUFFIX_BYTES);
    has_v9 = true;
    has_established = has_committed = false;
    unsigned char original_v9[sizeof(legacy_v9)];
    memcpy(original_v9, legacy_v9, sizeof(legacy_v9));
    const size_t writes_before_migration = writes;
    assert(boot() == ESP_OK && !has_committed && writes == writes_before_migration);
    assert(legacy_closes == legacy_opens);
    static panel_profile_t migrated; migrated = active;
    migrated.brightness = 55;
    assert(panel_profile_save(&migrated) == ESP_OK && has_committed && boot() == ESP_OK && active.brightness == 55);
    assert(!memcmp(original_v9, legacy_v9, sizeof(legacy_v9)));
    static panel_profile_t uncertain; uncertain = active;
    uncertain.brightness = 56;
    fail_commit = failure_persists = true;
    assert(panel_profile_save(&uncertain) == ESP_FAIL && !writable && active.brightness == 55);
    assert(panel_profile_save(&uncertain) == ESP_ERR_INVALID_STATE);
    fail_commit = failure_persists = false;
    assert(boot() == ESP_OK && active.brightness == 56);
    static panel_profile_t refused; refused = active;
    refused.brightness = 57;
    fail_set = true;
    assert(panel_profile_save(&refused) == ESP_FAIL && !writable && active.brightness == 56);
    fail_set = false;
    assert(boot() == ESP_OK && active.brightness == 56);
    has_established = has_committed = false;
    assert(boot() == ESP_OK);
    static panel_profile_t interrupted; interrupted = active;
    interrupted.brightness = 59;
    const size_t writes_before_marker = writes, markers_before = marker_writes;
    fail_commit = failure_persists = true;
    assert(panel_profile_save(&interrupted) == ESP_FAIL && !writable && has_established && !has_committed);
    assert(writes == writes_before_marker && marker_writes == markers_before + 1);
    const unsigned opens_before_interrupted = legacy_opens;
    fail_commit = failure_persists = false;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable && legacy_opens == opens_before_interrupted);
    has_established = false;
    legacy_open_result = ESP_ERR_NVS_NOT_FOUND;
    assert(boot() == ESP_OK && active.page_count == 1 && !active.controller_count);
    assert(!memcmp(original_v9, legacy_v9, sizeof(legacy_v9)));
    assert(current_closes > 0);
    static panel_profile_t actions; actions = maximum;
    actions.revision = active.revision;
    for (unsigned mode = PROFILE_CUE_LIVE; mode <= PROFILE_CUE_BLANK; ++mode) {
        actions.playback[0].mode = mode;
        memset(actions.playback[0].file, 0, sizeof(actions.playback[0].file));
        assert(panel_profile_save(&actions) == ESP_OK && boot() == ESP_OK);
        assert(active.playback[0].mode == mode && !active.playback[0].file[0]);
        assert(committed_size == stored_size(&maximum));
        actions = active;
    }
    actions.playback[0].mode = PROFILE_CUE_COLOUR + 1;
    assert(panel_profile_save(&actions) == ESP_ERR_INVALID_ARG);
    actions = active;
    strcpy(actions.playback[0].file, "Unexpected.scn");
    assert(panel_profile_save(&actions) == ESP_ERR_INVALID_ARG);
    actions = active;
    actions.playback[0].file[1] = 'x';
    assert(panel_profile_save(&actions) == ESP_ERR_INVALID_ARG);
    committed.schema_version = 9;
    committed_size -= PROFILE_V17_SUFFIX_BYTES - PROFILE_V9_SUFFIX_BYTES;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable); /* Old schema cannot smuggle new modes. */
    committed.schema_version = PROFILE_SCHEMA_VERSION;
    committed_size += PROFILE_V17_SUFFIX_BYTES - PROFILE_V9_SUFFIX_BYTES;
    assert(boot() == ESP_OK);
    actions = active;
    actions.playback[0].mode = PROFILE_CUE_FILE_LOOP;
    actions.visuals[0].immediate_touch = 0; /* Schema 9 required zero reserved bytes. */
    strcpy(actions.playback[0].file, "Venue.scn");
    assert(panel_profile_save(&actions) == ESP_OK);
    committed.schema_version = 9;
    committed_size -= PROFILE_V17_SUFFIX_BYTES - PROFILE_V9_SUFFIX_BYTES;
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && committed.schema_version == 9);
    assert(active.playback[0].mode == PROFILE_CUE_FILE_LOOP); /* In-memory migration leaves durable bytes intact. */
    actions = active;
    actions.playback[0].mode = PROFILE_CUE_COLOUR;
    memset(actions.playback[0].file, 0, sizeof(actions.playback[0].file));
    actions.colours[0] = (profile_cue_colour_t){.pixel_type = "WS2811", .channels = 5,
        .white_mode = PROFILE_COLOUR_WARM_COOL, .values = {255, 128, 64, 10, 30}};
    assert(panel_profile_save(&actions) == ESP_OK && boot() == ESP_OK);
    assert(!memcmp(&active.colours[0], &actions.colours[0], sizeof(profile_cue_colour_t)));
    /* All historical colour records migrate without writes or a value change. */
    for(unsigned schema=11;schema<=16;++schema){
        recovery_ceiling=schema;assert(panel_profile_save(&active)==ESP_OK && committed.schema_version==schema);
        const size_t prior=writes;assert(boot()==ESP_OK && writes==prior);
        assert(!memcmp(&active.colours[0],&actions.colours[0],sizeof(profile_cue_colour_t)));
    }
    recovery_ceiling=PROFILE_SCHEMA_VERSION;
    active.colours[0].bits=16;active.colours[0].rgb_level=panel_rgb_level_encode(32768);
    const unsigned exact[]={65535,12345,1,50123,65432};for(unsigned i=0;i<5;++i)active.colours[0].values[i]=exact[i];
    assert(panel_profile_save(&active)==ESP_OK && committed.schema_version==PROFILE_SCHEMA_VERSION && boot()==ESP_OK);
    assert(active.colours[0].bits==16 && panel_rgb_level(active.colours[0].rgb_level)==32768);
    for(unsigned i=0;i<5;++i)assert(active.colours[0].values[i]==exact[i]);
    recovery_ceiling=16;const size_t before_precision=writes;assert(panel_profile_save(&active)==ESP_ERR_NOT_SUPPORTED && writes==before_precision);
    active.colours[0].bits=0;assert(panel_profile_save(&active)==ESP_ERR_INVALID_ARG);
    active.colours[0]=actions.colours[0];active.colours[0].rgb_level=panel_rgb_level_encode(0);
    assert(panel_profile_save(&active)==ESP_ERR_NOT_SUPPORTED && writes==before_precision);
    recovery_ceiling=PROFILE_SCHEMA_VERSION;active.colours[0]=actions.colours[0];assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK);
    static panel_profile_t invalid_colour; invalid_colour = active;
    invalid_colour.colours[0].reserved_padding = 1;
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    invalid_colour.colours[0].reserved = 1;
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    invalid_colour.colours[0].channels = 4;
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    invalid_colour.colours[0].white_mode = 2;
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    strcpy(invalid_colour.colours[0].pixel_type, " WS2811");
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    invalid_colour.colours[1] = invalid_colour.colours[0]; /* Metadata must belong to a Colour binding. */
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    invalid_colour = active;
    invalid_colour.playback[0].mode = PROFILE_CUE_LIVE;
    assert(panel_profile_save(&invalid_colour) == ESP_ERR_INVALID_ARG);
    committed.schema_version = 10;
    committed_size -= PROFILE_V17_SUFFIX_BYTES - PROFILE_V9_SUFFIX_BYTES;
    assert(boot() == ESP_ERR_INVALID_STATE && !writable);
    committed.schema_version = PROFILE_SCHEMA_VERSION;
    committed_size += PROFILE_V17_SUFFIX_BYTES - PROFILE_V9_SUFFIX_BYTES;
    assert(boot() == ESP_OK);
    actions = active;
    actions.colours[0].channels = 3;
    actions.colours[0].white_mode = PROFILE_COLOUR_RAW;
    actions.colours[0].values[3] = actions.colours[0].values[4] = 0;
    assert(panel_profile_save(&actions) == ESP_OK && boot() == ESP_OK);
    assert(active.colours[0].channels == 3 && active.colours[0].values[2] == 64);
    static panel_profile_t grouped;
    default_profile(&grouped);
    grouped.revision = active.revision;
    grouped.controller_count = 2;
    grouped.controllers[0] = maximum.controllers[0];
    grouped.controllers[1] = maximum.controllers[1];
    grouped.group_count = 1;
    strcpy(grouped.groups[0].id, "lobby");
    strcpy(grouped.groups[0].name, "Lobby");
    grouped.groups[0].members = 3;
    assert(panel_profile_save(&grouped) == ESP_OK && boot() == ESP_OK);
    assert(active.group_count == 1 && active.groups[0].members == 3 && !strcmp(active.groups[0].name, "Lobby"));
    static panel_profile_t invalid_group; invalid_group = active;
    invalid_group.groups[0].members = 4;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; invalid_group.groups[0].members = 0;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; invalid_group.group_count = 2; invalid_group.groups[1] = invalid_group.groups[0];
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; invalid_group.group_count = PROFILE_MAX_GROUPS + 1;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; strcpy(invalid_group.groups[0].id, "lobby\n");
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; strcpy(invalid_group.groups[1].name, "Hidden");
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    const size_t writes_before_v11 = writes;
    committed.schema_version = 11;
    committed_size -= PROFILE_V17_SUFFIX_BYTES - PROFILE_V11_SUFFIX_BYTES;
    pack_profile_suffix((unsigned char *)&committed+committed_size-PROFILE_V11_SUFFIX_BYTES,&active,11,PROFILE_V11_SUFFIX_BYTES);
    assert(boot() == ESP_OK && active.schema_version == PROFILE_SCHEMA_VERSION && !active.group_count);
    assert(active.controller_count == 2 && active.brightness == grouped.brightness && writes == writes_before_v11);
    assert(panel_profile_save(&active) == ESP_OK && boot() == ESP_OK && !active.group_count);
    /* Recovery encodings must remain readable before features use the new tail. */
    recovery_ceiling = 11;
    active.brightness = 73;
    assert(panel_profile_save(&active) == ESP_OK && committed.schema_version == 11 && boot() == ESP_OK);
    assert(active.schema_version == PROFILE_SCHEMA_VERSION && active.brightness == 73);
    grouped.revision = active.revision;
    const size_t before_refused_group = writes;
    assert(panel_profile_save(&grouped) == ESP_ERR_NOT_SUPPORTED && writes == before_refused_group);
    recovery_ceiling = 12;
    assert(panel_profile_save(&grouped) == ESP_OK && committed.schema_version == 12 && boot() == ESP_OK);
    assert(active.group_count == 1 && active.groups[0].members == 3 && active.cue_groups[0] == 0);
    static panel_profile_t group_cue; group_cue = active;
    group_cue.pages[0].cue_count = group_cue.playback_count = 1;
    strcpy(group_cue.pages[0].cues[0].id, "cue-0000000000000001");
    strcpy(group_cue.pages[0].cues[0].label, "Lobby scene");
    group_cue.pages[0].cues[0].visible = true;
    group_cue.playback[0] = (profile_cue_playback_t){.slot=0,.mode=PROFILE_CUE_FILE_LOOP,.file="Lobby.scn"};
    strcpy(group_cue.playback[0].mac, group_cue.controllers[0].mac);
    group_cue.cue_groups[0] = 1;
    strcpy(group_cue.group_files[0][0], "Lobby.scn");
    strcpy(group_cue.group_files[0][1], "Bar.scn");
    assert(panel_profile_save(&group_cue) == ESP_ERR_NOT_SUPPORTED);
    recovery_ceiling = 13;
    assert(panel_profile_save(&group_cue) == ESP_OK && boot() == ESP_OK);
    assert(panel_profile_group_files_complete(&active,0) && !strcmp(active.group_files[0][1],"Bar.scn"));
    group_cue = active;
    group_cue.group_files[0][1][0] = 0;
    memset(group_cue.group_files[0][1],0,sizeof(group_cue.group_files[0][1]));
    assert(!panel_profile_group_files_complete(&group_cue,0));
    assert(panel_profile_save(&group_cue) == ESP_OK && boot() == ESP_OK); /* Retain missing selection for repair. */
    invalid_group = active; invalid_group.group_media[0] = 1;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; strcpy(invalid_group.group_files[0][2], "Hidden.scn");
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; invalid_group.cue_groups[1] = 1;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; invalid_group.cue_groups[0] = 2;
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    invalid_group = active; strcpy(invalid_group.playback[0].mac,invalid_group.controllers[1].mac);
    assert(panel_profile_save(&invalid_group) == ESP_ERR_INVALID_ARG);
    recovery_ceiling = 0;
    assert(panel_profile_save(&active) == ESP_ERR_NOT_SUPPORTED);
    recovery_ceiling = 13;
    const size_t before_accent=writes;
    active.interface_accent=0x3564C9;
    assert(panel_profile_save(&active)==ESP_ERR_NOT_SUPPORTED && writes==before_accent);
    recovery_ceiling=PROFILE_SCHEMA_VERSION;
    assert(panel_profile_save(&active)==ESP_OK && committed.schema_version==PROFILE_SCHEMA_VERSION && boot()==ESP_OK);
    assert(panel_profile_accent(&active)==0x3564C8);
    static panel_profile_t bad_accent;bad_accent=active;bad_accent.interface_accent=0x1000001;
    assert(panel_profile_save(&bad_accent)==ESP_ERR_INVALID_ARG);
    active.interface_accent=1;assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && panel_profile_accent(&active)==0);
    active.interface_accent=0;assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && panel_profile_accent(&active)==0xF15A2C);
    recovery_ceiling=14;active.language=1;const size_t before_language=writes;
    assert(panel_profile_save(&active)==ESP_ERR_NOT_SUPPORTED && writes==before_language);
    recovery_ceiling=PROFILE_SCHEMA_VERSION;
    assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && active.language==1);
    active.language=3;assert(panel_profile_save(&active)==ESP_ERR_INVALID_ARG);
    active.language=2;assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && active.language==2);
    active.language=0;assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && active.language==0);
    assert(panel_profile_colour_preset(&active,0)==0xFF0000 && panel_profile_colour_preset(&active,1)==0x00FF00 && panel_profile_colour_preset(&active,2)==0x0000FF);
    recovery_ceiling=15;const size_t before_presets=writes;
    assert(panel_profile_save(&active)==ESP_OK && committed.schema_version==15);
    const size_t after_default=writes;assert(boot()==ESP_OK && writes==after_default && !active.colour_presets[0]);
    active.colour_presets[0]=0x123457;active.colour_presets[1]=1;active.colour_presets[2]=0x1000000;
    assert(panel_profile_save(&active)==ESP_ERR_NOT_SUPPORTED && writes==after_default);
    recovery_ceiling=PROFILE_SCHEMA_VERSION;
    assert(panel_profile_save(&active)==ESP_OK && committed.schema_version==PROFILE_SCHEMA_VERSION && boot()==ESP_OK);
    assert(panel_profile_colour_preset(&active,0)==0x123456 && panel_profile_colour_preset(&active,1)==0 && panel_profile_colour_preset(&active,2)==0xFFFFFF);
    active.colour_presets[1]=0x1000001;assert(panel_profile_save(&active)==ESP_ERR_INVALID_ARG);
    memset(active.colour_presets,0,sizeof(active.colour_presets));
    assert(panel_profile_save(&active)==ESP_OK && boot()==ESP_OK && writes>before_presets);
    puts("Colour presets passed factory RGB, read-only schema 15 migration, black/white/custom persistence, bounds and recovery-compatible refusal.");
    puts("Native language passed persisted French/Spanish/English, bounds and older-recovery refusal.");
    puts("Global accent passed persistence, custom black, orange restoration and recovery-ceiling refusal.");
    puts("Group cue mappings passed distinct files, incomplete retention, hidden-state refusal, schema 12 migration and recovery-compatible writes.");
    puts("Groups passed compact save/reload, membership and ID validation, capacity, hidden-state refusal and read-only schema 11 migration.");
    puts("Saved Colour metadata passed compact persistence, RGB/RGBWX values and role, unused-slot, reserved-byte and old-schema refusals.");
    puts("Saved Live and Blank modes passed reload, canonical validation and schema 9 migration without extra record bytes.");
    puts("Dedicated profile storage passed read-only migration, authoritative empty state, interrupted-migration holds and no-fallback faults.");
    puts("Native profile tests passed: legacy migration, controller and layout save/reload, rejected edits and failed commit.");
    return 0;
}
