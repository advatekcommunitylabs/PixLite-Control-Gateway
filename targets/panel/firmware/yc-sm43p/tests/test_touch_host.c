#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "lvgl.h"
#include "../main/panel_profile.h"
#include "../main/panel_logo.h"
#include "logo_fixture.h"
static uint8_t fixture_logo[PANEL_LOGO_BYTES] = {80,76,71,1};
static size_t fixture_logo_size = 16;
esp_err_t panel_logo_start(void) { return ESP_OK; }
esp_err_t panel_logo_version(uint32_t *version) {*version=panel_logo_record_revision(fixture_logo);return ESP_OK;}
esp_err_t panel_logo_read(uint8_t *record,size_t *size) {assert(*size>=fixture_logo_size);memcpy(record,fixture_logo,fixture_logo_size);*size=fixture_logo_size;return ESP_OK;}
#include "../main/pixlite_verify.h"
#include "../main/profile_auth.h"
#include "../main/profile_identity.h"
#include "../main/panel_network_store.h"
#include "../main/panel_network_eth.h"
#include "../main/panel_network_web.h"
#include "../main/adar_control.h"
#include "../main/adar_discovery.h"
static adar_roster_t fixture_discovered;
static esp_err_t fixture_scan_result;
static unsigned fixture_scans;
esp_err_t adar_discover_roster(adar_roster_t *roster)
{
    ++fixture_scans;
    if (fixture_scan_result == ESP_OK) *roster = fixture_discovered;
    return fixture_scan_result;
}
static unsigned fixture_adar_saves;
static adar_policy_t fixture_adar_policy = {.name = "Advatek Touch Panel", .epoch = 1};
esp_err_t adar_policy_load(adar_policy_t *value) { *value = fixture_adar_policy; return ESP_OK; }
esp_err_t adar_policy_store(const adar_policy_t *before, const adar_policy_t *after, bool *uncertain)
{ *uncertain = false; if (before->epoch != fixture_adar_policy.epoch) return ESP_ERR_INVALID_STATE; fixture_adar_policy = *after; ++fixture_adar_saves; return ESP_OK; }
#include "cue_layout.h"
#include <stdlib.h>
#ifdef __TINYC__
#include <math.h>
#define fmodf(x, y) ((float)fmod((double)(x), (double)(y)))
#define sinf(x) ((float)sin((double)(x)))
#define cosf(x) ((float)cos((double)(x)))
#define sqrtf(x) ((float)sqrt((double)(x)))
#define atan2f(y, x) ((float)atan2((double)(y), (double)(x)))
#endif
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_ERROR_CHECK(expr) assert((expr) == ESP_OK)
#define ESP_ERROR_CHECK_WITHOUT_ABORT(expr) ESP_ERROR_CHECK(expr)

static bool fixture_initial_code = true, fixture_quiesced;
static unsigned fixture_auth_starts, fixture_profile_starts, fixture_ethernet_starts;
static unsigned fixture_reset_requests, fixture_restarts;
static esp_err_t fixture_reset_result = ESP_OK, fixture_reset_boot = ESP_OK;
esp_err_t panel_factory_reset_request(void) { ++fixture_reset_requests; return fixture_reset_result; }
esp_err_t panel_factory_reset_resume(void) { return fixture_reset_boot; }
static void esp_restart(void) { ++fixture_restarts; }
const char *profile_initial_code(void) { return fixture_initial_code ? "02ABCDEF1234" : NULL; }
esp_err_t profile_auth_start(void) { ++fixture_auth_starts; return ESP_OK; }
static unsigned fixture_generation = 1;
static profile_operator_policy_t fixture_operator = {.generation = 1};
profile_operator_policy_t profile_operator_policy(void) { return fixture_operator; }
profile_auth_result_t profile_operator_attempt(const unsigned char *code, size_t length, unsigned *generation)
{
    if (length != 4 || memcmp(code, "1234", 4) != 0) return PROFILE_AUTH_REFUSED;
    *generation = fixture_operator.generation;
    return PROFILE_AUTH_ACCEPTED;
}
unsigned profile_auth_generation(void) { return fixture_generation; }
esp_err_t profile_auth_apply(unsigned generation, esp_err_t (*action)(void *), void *context) {
    return !fixture_quiesced && generation == fixture_generation ? action(context) : ESP_ERR_INVALID_STATE;
}
esp_err_t profile_auth_quiesce(unsigned generation, esp_err_t (*action)(void *), void *context) {
    if (fixture_quiesced || generation != fixture_generation) return ESP_ERR_INVALID_STATE;
    fixture_quiesced = true; ++fixture_generation;
    return action(context);
}
profile_auth_result_t profile_local_auth_attempt(const unsigned char *code, size_t length, unsigned *generation) {
    if (length != 6 || memcmp(code, "314159", 6) != 0) return PROFILE_AUTH_REFUSED;
    *generation = fixture_generation;
    return PROFILE_AUTH_ACCEPTED;
}
static void mbedtls_platform_zeroize(void *buffer, size_t length) { memset(buffer, 0, length); }
#define pdPASS 1
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) assert((*(lock))++ == 0)
#define portEXIT_CRITICAL(lock) assert(--(*(lock)) == 0)
static void (*pending_verification)(void *);
static int xTaskCreate(void (*worker)(void *), const char *name, unsigned stack, void *arg, unsigned priority, void *handle) {
    assert(pending_verification == NULL);
    pending_verification = worker;
    return pdPASS;
}
static void vTaskDelete(void *task) {}
static bool fixture_frame_timeout;
#define pdMS_TO_TICKS(ms) (ms)
static void vTaskDelay(unsigned milliseconds) {
    lv_tick_inc(milliseconds);
    if (!fixture_frame_timeout) lv_timer_handler();
}
static unsigned boot_decisions;
static bool boot_healthy;
static bool fixture_writes_allowed = true;
bool ota_boot_profile_write_allowed(void) { return fixture_writes_allowed; }
esp_err_t ota_boot_finish(bool healthy) { ++boot_decisions; boot_healthy = healthy; return ESP_OK; }
static unsigned backlight;
static esp_err_t board_backlight_set(unsigned brightness) { backlight = brightness; return ESP_OK; }
static uint32_t fixture_revision = 1;
static uint32_t esp_random(void)
{
    static uint32_t value = 0x10203040;
    return value++;
}
uint32_t panel_profile_revision(void) { return fixture_revision; }
static int64_t esp_timer_get_time(void) { return (int64_t)lv_tick_get() * 1000; }
static bool fixture_playback_enabled;
static bool fixture_auto_reads;
static unsigned fixture_credential_epoch;
bool pixlite_clock_ready(void) { return fixture_auto_reads; }
void pixlite_pause_background(void) {}
static bool fixture_background_active;
bool pixlite_background_active(void) { return fixture_background_active; }
unsigned pixlite_native_credential_epoch(void) { return fixture_credential_epoch; }
static bool fixture_group_run, fixture_group_bad_layout, fixture_live_colour_group;
static unsigned fixture_live_group_writes;
static pixlite_colour_selection_t fixture_live_group_values[2];
static unsigned group_requests, group_expire_after;
static bool skip_second_member;
static pixlite_play_result_t group_results[16];
static char group_files_sent[16][64];
static unsigned playback_calls, live_calls, blank_calls, intensity_applies, intensity_releases, colour_calls;
static const profile_controller_t *fixture_single_colour_target;
bool pixlite_colour_layout_matches(const pixlite_colour_layout_t *a, const pixlite_colour_layout_t *b)
{ return a->channels == b->channels && !strcmp(a->pixel_type,b->pixel_type); }
static pixlite_colour_selection_t dispatched_colour;
static pixlite_play_result_t fixture_playback_result = PIXLITE_PLAY_VERIFIED;
bool pixlite_playback_enabled(void) { return fixture_playback_enabled; }
pixlite_play_result_t pixlite_play_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_play_request_t *request) {
    if (request->action == PIXLITE_ACTION_COLOUR && fixture_single_colour_target) {
        assert(strcmp(controller->mac, fixture_single_colour_target->mac) == 0);
        assert(strcmp(controller->ip, fixture_single_colour_target->ip) == 0);
    } else {
        assert(strcmp(controller->mac, "02ABCDEF0001") == 0 && strcmp(controller->ip, "192.0.2.44") == 0);
    }
    assert(password == NULL && length == 0);
    assert(request->authorized(request->context));
    if (request->action == PIXLITE_ACTION_LIVE) {
        assert(request->file == NULL && !request->loop);
        ++live_calls;
    } else if (request->action == PIXLITE_ACTION_BLANK) {
        assert(request->file == NULL && !request->loop);
        ++blank_calls;
    } else if (request->action == PIXLITE_ACTION_INTENSITY_SET || request->action == PIXLITE_ACTION_INTENSITY_RELEASE) {
        assert(request->file == NULL && request->intensity_output == 0);
        if (request->action == PIXLITE_ACTION_INTENSITY_SET) {
            assert(request->intensity_percent == 70);
            ++intensity_applies;
        } else {
            assert(request->intensity_percent == 0);
            ++intensity_releases;
        }
    } else if (request->action == PIXLITE_ACTION_COLOUR) {
        assert(request->file == NULL && !request->loop);
        dispatched_colour = request->colour;
        ++colour_calls;
    } else {
        assert(request->action == PIXLITE_ACTION_FILE && strcmp(request->file, "Evening.pl") == 0 && request->loop);
        ++playback_calls;
    }
    return fixture_playback_result;
}
pixlite_play_result_t pixlite_play_native_controller(const profile_controller_t *controller,
    uint32_t revision, unsigned generation, const pixlite_play_request_t *request)
{
    assert(revision == fixture_revision && generation == fixture_generation);
    if (fixture_live_colour_group) {
        assert(request->authorized(request->context));
        assert(request->action == PIXLITE_ACTION_COLOUR && fixture_live_group_writes < 2);
        const unsigned index = fixture_live_group_writes++;
        assert(controller->mac[11] == "12"[index]);
        fixture_live_group_values[index] = request->colour;
        return fixture_playback_result;
    }
    if (fixture_group_run) {
        assert(request->authorized(request->context) && group_requests < 16);
        unsigned index = group_requests++;
        if (skip_second_member && index >= 1) ++index;
        assert(index < 16 && controller->mac[11] == "1234567890123456"[index]);
        if (request->file) strcpy(group_files_sent[index],request->file);
        if (request->action == PIXLITE_ACTION_COLOUR) {
            assert(request->colour.values[0] == 128 && request->colour.values[1] == 64 && request->colour.values[2] == 32);
        }
        if (group_expire_after && group_requests == group_expire_after) {
            lv_tick_inc(PIXLITE_FOREGROUND_TIMEOUT_US / 1000 + 1000);
        }
        return group_results[index];
    }
    return pixlite_play_controller(controller, NULL, 0, request);
}
// Keep transport simulated, but drive the same ordered member outcomes
// and expiry checks as the single-controller fixture.
void pixlite_play_native_batch(pixlite_native_row_t *rows, size_t count, uint32_t revision, unsigned generation)
{
    for (size_t i = 0; i < count; ++i) {
        const pixlite_play_request_t *request = &rows[i].request;
        rows[i].result = request->authorized(request->context)
            ? pixlite_play_native_controller(rows[i].controller, revision, generation, request)
            : PIXLITE_PLAY_BLOCKED;
    }
}
void pixlite_prune_native_credentials(uint32_t revision, unsigned generation) {}
static unsigned catalogue_reads, output_status_reads, diagnostic_reads;
static bool fixture_many_media, fixture_empty_media;
static pixlite_catalogue_result_t fixture_catalogue_state = PIXLITE_CATALOGUE_COMPLETE;
static pixlite_verify_result_t fixture_catalogue_result = PIXLITE_VERIFY_OK;
static unsigned power_reads;
static bool fixture_large_power;
static const char *fixture_catalogue_mac = "02ABCDEF0001";
static unsigned colour_layout_reads;
static unsigned fixture_group_mixed;
static unsigned fixture_colour_channels = 5;
static pixlite_verify_result_t fixture_colour_result = PIXLITE_VERIFY_OK;
pixlite_verify_result_t pixlite_read_native_colour_layout(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_colour_layout_t *layout)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert((fixture_group_run || fixture_live_colour_group || strcmp(controller->mac, fixture_catalogue_mac) == 0) && authority->revision == fixture_revision);
    ++colour_layout_reads;
    *layout = (pixlite_colour_layout_t){.channels = fixture_colour_channels, .pixel_type = "WS2811"};
    if (fixture_group_bad_layout && colour_layout_reads % 2 == 0) layout->channels=4;
    if ((fixture_group_run || fixture_live_colour_group) && fixture_group_mixed) {
        layout->channels = controller->mac[11] == '1' ? 3 : fixture_group_mixed;
        strcpy(layout->pixel_type,layout->channels == 3 ? "RGB head" : layout->channels == 4 ? "RGBW head" : "RGBWX head");
    }
    return fixture_colour_result;
}
static const char *fixture_read_mode = "playback", *fixture_read_operation;
static const char *fixture_read_file;
pixlite_verify_result_t pixlite_read_native_statistics(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_statistics_t *statistics)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert(strcmp(controller->mac, fixture_catalogue_mac) == 0 && authority->revision == fixture_revision);
    ++diagnostic_reads;
    *statistics = (pixlite_statistics_t){.address = "192.0.2.44", .has_temperature = true, .temperature = -2.5,
        .has_cpu = true, .cpu = 0, .port_count = PIXLITE_MAX_DIAGNOSTIC_PORTS};
    statistics->ports[0] = (pixlite_port_statistics_t){.has_link = true, .link_up = true,
        .speed = 100, .has_duplex = true, .full_duplex = true};
    statistics->ports[7] = (pixlite_port_statistics_t){.has_link = true, .speed = 1000, .has_duplex = true};
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_read_native_power(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_power_t *power)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert(strcmp(controller->mac, fixture_catalogue_mac) == 0 && authority->revision == fixture_revision);
    ++power_reads;
    *power = (pixlite_power_t){.capability = {.ports = 4, .banks = 2, .electronic_fuse = true, .port_voltage = true},
        .bank_mv = {{true, 12001}, {true, 12004}},
        .ports = {{{true, 0}, {true, 12000}, PIXLITE_FUSE_ACTIVE},
            {{true, 8000}, {true, 12000}, PIXLITE_FUSE_OVERCURRENT},
            {{true, 1000}, {true, 12000}, PIXLITE_FUSE_INACTIVE},
            {{true, 1000}, {true, 12000}, PIXLITE_FUSE_UNKNOWN}}};
    if (fixture_large_power) {
        power->capability = (pixlite_power_capability_t){.ports = 16, .banks = 2};
        power->bank_mv[1] = power->bank_mv[0];
        power->ports[15].fuse = PIXLITE_FUSE_BLOWN;
    }
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_read_native_intensity(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_intensity_t *intensity)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert(strcmp(controller->mac, fixture_catalogue_mac) == 0 && authority->revision == fixture_revision);
    *intensity = (pixlite_intensity_t){0};
    intensity->outputs[0] = (pixlite_intensity_output_t){.present = true, .high_priority = true,
        .live_factor = 160, .programmed_factor = 96};
    intensity->outputs[3] = (pixlite_intensity_output_t){.present = true, .live_factor = 0, .programmed_factor = 32};
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_read_native_status(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_status_t *status)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert(strcmp(controller->mac, fixture_catalogue_mac) == 0 && authority->revision == fixture_revision);
    ++output_status_reads;
    *status = (pixlite_status_t){.mode = fixture_read_mode, .operation = fixture_read_operation};
    if (fixture_read_file) strcpy(status->file, fixture_read_file);
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_read_native_catalogue(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_native_catalogue_t *catalogue)
{
    if (!authority->authorized(authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    assert(strcmp(controller->mac, fixture_catalogue_mac) == 0 && authority->revision == fixture_revision);
    ++catalogue_reads;
    catalogue->status = (pixlite_status_t){.mode = fixture_read_mode, .operation = fixture_read_operation};
    catalogue->power = (pixlite_power_capability_t){.ports = 4, .banks = 1, .electronic_fuse = true};
    catalogue->state = fixture_catalogue_state;
    if (fixture_catalogue_result != PIXLITE_VERIFY_OK || fixture_catalogue_state != PIXLITE_CATALOGUE_COMPLETE) {
        catalogue->count = 1;
        strcpy(catalogue->files[0], "Unverified.scn");
        return fixture_catalogue_result;
    }
    if (fixture_empty_media) return PIXLITE_VERIFY_OK;
    if (fixture_many_media) {
        catalogue->count = PIXLITE_MAX_MEDIA;
        for (size_t i = 0; i < catalogue->count; ++i) {
            snprintf(catalogue->files[i], sizeof(catalogue->files[i]),
                "Scene %03u long label with several words for display review.scn", (unsigned)i);
        }
        return PIXLITE_VERIFY_OK;
    }
    catalogue->count = 2;
    strcpy(catalogue->files[0], "Rainbow.scn");
    strcpy(catalogue->files[1], "Evening.pl");
    return PIXLITE_VERIFY_OK;
}
static unsigned fixture_brightness;
static uint32_t fixture_accent;
static unsigned fixture_language;
static int fixture_home_page = -1;
static unsigned fixture_idle_minutes = 1;
static bool fixture_wake = true;
static char fixture_wake_message[PROFILE_WAKE_TITLE_BYTES];
static unsigned fixture_profile_saves;
static esp_err_t fixture_profile_save_result = ESP_OK;
static bool fixture_mode_cues;
static bool fixture_light_switch;
static unsigned fixture_controllers;
static bool fixture_commissioning;
static profile_controller_t fixture_commissioned[PROFILE_MAX_CONTROLLERS];
static bool fixture_link;
static const char *fixture_ip;
static uint32_t fixture_mask = 0xffff0000;
static panel_network_settings_t fixture_network_saved = {.automatic = true};
static panel_network_settings_t fixture_network_active = {.automatic = true};
static unsigned network_applies, network_saves;
static panel_network_acd_state_t fixture_acd;
static bool fixture_delay_static;
panel_network_acd_state_t panel_network_eth_acd_state(void) { return fixture_acd; }
esp_err_t panel_network_load(panel_network_settings_t *settings)
{
    *settings = fixture_network_saved;
    return ESP_OK;
}
bool panel_network_eth_apply(const panel_network_settings_t *settings)
{
    ++network_applies;
    fixture_network_active = *settings;
    fixture_acd = settings->automatic ? PANEL_NETWORK_ACD_OFF : PANEL_NETWORK_ACD_READY;
    if (!settings->automatic && fixture_delay_static) {
        fixture_network_active.address = 0;
        fixture_acd = PANEL_NETWORK_ACD_PROBING;
    }
    return true;
}
bool panel_network_eth_matches(const panel_network_settings_t *settings)
{
    return fixture_link && (settings->automatic || fixture_acd == PANEL_NETWORK_ACD_READY) &&
        fixture_network_active.automatic == settings->automatic &&
        fixture_network_active.address == settings->address;
}
panel_network_save_t panel_network_store(const panel_network_settings_t *expected,
                                         const panel_network_settings_t *settings)
{
    assert(expected->automatic == fixture_network_saved.automatic);
    ++network_saves;
    fixture_network_saved = *settings;
    return PANEL_NETWORK_SAVED;
}
bool panel_network_eth_read(panel_network_settings_t *settings)
{
    if (!fixture_link || !fixture_ip) return false;
    panel_network_settings_t current = {.mask = 0xffff0000};
    if (!panel_network_parse_ipv4(fixture_ip, &current.address) || !panel_network_valid(&current)) return false;
    *settings = current;
    return true;
}
bool panel_network_eth_ipv4(uint32_t *address, uint32_t *mask)
{
    uint32_t value;
    if (!fixture_link || !fixture_ip || !fixture_mask || !panel_network_parse_ipv4(fixture_ip, &value)) return false;
    *address = value;
    *mask = fixture_mask;
    return true;
}
bool panel_network_eth_start(void) { return true; }
static profile_identity_t fixture_identity = {.origin = "https://169.254.25.7"};
const profile_identity_t *profile_identity_get(void) { return &fixture_identity; }
static bool fixture_edit_cues;
static panel_profile_t fixture_cue_profile;
void panel_profile_snapshot(panel_profile_t *profile) {
    if (fixture_edit_cues && fixture_cue_profile.revision) {
        *profile = fixture_cue_profile;
        profile->revision = fixture_revision;
        return;
    }
    memset(profile, 0, sizeof(*profile));
    profile->page_count = sizeof(cue_pages) / sizeof(cue_pages[0]);
    profile->home_page = fixture_home_page < 0 ? initial_cue_page : (unsigned)fixture_home_page;
    profile->interface_accent=fixture_accent;profile->language=fixture_language;
    profile->brightness = fixture_brightness ? fixture_brightness : initial_panel_brightness;
    profile->revision = fixture_revision;
    profile->idle_minutes = fixture_idle_minutes;
    profile->wake_enabled = fixture_wake;
    profile->power_page_enabled = 1;
    profile->colour_page_enabled = 1;
    profile->controller_count = fixture_controllers;
    if (fixture_commissioning) memcpy(profile->controllers, fixture_commissioned, sizeof(fixture_commissioned));
    strcpy(profile->wake_title, fixture_wake_message[0] ? fixture_wake_message : initial_panel_wake_title);
    for (size_t i = 0; i < profile->page_count; ++i) {
        profile_page_t *page = &profile->pages[i];
        strcpy(page->id, cue_pages[i].id);
        strcpy(page->name, cue_pages[i].name);
        page->cue_count = cue_pages[i].count;
        for (size_t j = 0; j < page->cue_count; ++j) {
            strcpy(page->cues[j].id, cue_pages[i].tiles[j].id);
            strcpy(page->cues[j].label, cue_pages[i].tiles[j].label);
            page->cues[j].visible = 1;
            unsigned glyph = 0;
            while (panel_profile_icon(glyph) && strcmp(panel_profile_icon(glyph), cue_pages[i].tiles[j].icon)) ++glyph;
            assert(panel_profile_icon(glyph));
            profile->visuals[i * PROFILE_MAX_CUES + j] = (profile_cue_visual_t){.icon = glyph,
                .accent = cue_pages[i].tiles[j].accent, .fixed = cue_pages[i].tiles[j].accent != 0xF15A2C};
        }
    }
    if (fixture_edit_cues) {
        profile->controllers[0] = (profile_controller_t){.mac = "02ABCDEF0001",
            .ip = "192.0.2.44", .model = "PixLite Mk3"};
        profile->playback_count = 3;
        profile->playback[0] = (profile_cue_playback_t){.slot = 0, .mac = "02ABCDEF0001", .file = "A.scn"};
        profile->playback[1] = (profile_cue_playback_t){.slot = 1, .mac = "02ABCDEF0001", .file = "B.pl", .mode = 1};
        profile->playback[2] = (profile_cue_playback_t){.slot = PROFILE_MAX_CUES, .mac = "02ABCDEF0001", .file = "C.scn"};
        if (fixture_mode_cues) {
            profile->playback[0].mode = PROFILE_CUE_LIVE;
            profile->playback[1].mode = PROFILE_CUE_BLANK;
            memset(profile->playback[0].file, 0, sizeof(profile->playback[0].file));
            memset(profile->playback[1].file, 0, sizeof(profile->playback[1].file));
        }
        if (fixture_light_switch) {
            assert(profile->page_count < PROFILE_MAX_PAGES);
            profile->home_page = profile->page_count++;
            profile->pages[profile->home_page] = (profile_page_t){
                .id = "switch-0123456789abcdef", .name = "Lights", .cue_count = 2,
                .cues = {
                    {.id = "cue-0123456789abcdef", .label = "On", .visible = 1},
                    {.id = "cue-0123456789abcdee", .label = "Off", .visible = 1},
                },
            };
            const size_t slot = profile->home_page * PROFILE_MAX_CUES;
            profile->playback[profile->playback_count++] = (profile_cue_playback_t){
                .slot = slot, .mac = "02ABCDEF0001", .file = "Evening.pl", .mode = PROFILE_CUE_FILE_LOOP,
            };
            profile->playback[profile->playback_count++] = (profile_cue_playback_t){
                .slot = slot + 1, .mac = "02ABCDEF0001", .mode = PROFILE_CUE_BLANK,
            };
        }
        fixture_cue_profile = *profile;
    }
}
esp_err_t panel_profile_save(panel_profile_t *profile) {
    if (profile->revision != fixture_revision) return ESP_ERR_INVALID_VERSION;
    if (fixture_profile_save_result != ESP_OK) return fixture_profile_save_result;
    fixture_brightness = profile->brightness;
    fixture_accent = profile->interface_accent;fixture_language=profile->language;
    fixture_home_page = profile->home_page;
    fixture_idle_minutes = profile->idle_minutes;
    fixture_wake = profile->wake_enabled;
    strcpy(fixture_wake_message, profile->wake_title);
    if (fixture_commissioning) {
        fixture_controllers = profile->controller_count;
        memcpy(fixture_commissioned, profile->controllers, sizeof(fixture_commissioned));
    }
    ++fixture_profile_saves;
    profile->revision = ++fixture_revision;
    if (fixture_edit_cues) fixture_cue_profile = *profile;
    return ESP_OK;
}
const cue_tile_t *panel_profile_find_cue(const char *id) {
    for (size_t i = 0; i < sizeof(cue_pages) / sizeof(cue_pages[0]); ++i)
        for (size_t j = 0; j < cue_pages[i].count; ++j)
            if (strcmp(cue_pages[i].tiles[j].id, id) == 0) return &cue_pages[i].tiles[j];
    return NULL;
}




#define CONFIG_BOARD_ETH_CH390_ENABLE 1
#define ESP_LOGE(...) ((void)0)
typedef void *httpd_handle_t;
typedef struct { int unused; } httpd_ssl_config_t;
typedef struct { int unused; } lvgl_port_cfg_t;
#define ESP_LVGL_PORT_INIT_CONFIG() {0}
static esp_err_t esp_netif_init(void) { ++fixture_ethernet_starts; return ESP_OK; }
static esp_err_t esp_event_loop_create_default(void) { return ESP_OK; }
static esp_err_t board_ethernet_ch390_init(void) { return ESP_OK; }
static esp_err_t board_ethernet_ch390_try_start(void) { return ESP_OK; }
static bool board_ethernet_ch390_link_up(void) { return fixture_link; }
static bool board_ethernet_ch390_get_ip(char *address, size_t capacity) {
    if (fixture_ip == NULL) return false;
    return snprintf(address, capacity, "%s", fixture_ip) < (int)capacity;
}
static void lvgl_rt_fill_port_cfg(lvgl_port_cfg_t *config) {}
static esp_err_t board_display_start_with_lvgl_cfg(const lvgl_port_cfg_t *config) { return ESP_OK; }
static esp_err_t lvgl_rt_start_hw_tick_1ms(void) { return ESP_OK; }
static esp_err_t board_backlight_init(void) { return ESP_OK; }
static bool fixture_profile_error;
esp_err_t panel_profile_start(void) { ++fixture_profile_starts; return fixture_profile_error ? ESP_FAIL : ESP_OK; }
esp_err_t web_preview_start(void) { return fixture_commissioning ? ESP_FAIL : ESP_OK; }
static bool lvgl_port_lock(int timeout) { return true; }
static void lvgl_port_unlock(void) {}

#include "../main/panel_services.h"
static panel_services_t fixture_services = {.revision=1,.http=false,.ntp_server="pool.ntp.org"};
static unsigned fixture_services_saves;
esp_err_t panel_services_start(void) {return ESP_OK;}
bool panel_services_available(void) {return true;}
bool panel_services_http(void) {return fixture_services.http;}
bool panel_services_read(panel_services_t *settings) {*settings=fixture_services;return true;}
esp_err_t panel_services_save(const panel_services_t *settings) {
    if(settings->revision!=fixture_services.revision||!panel_services_valid(settings))return ESP_ERR_INVALID_STATE;
    fixture_services=*settings;++fixture_services.revision;++fixture_services_saves;return ESP_OK;
}
esp_err_t panel_time_start(void) {return ESP_OK;}
const char *panel_time_status(void) {return fixture_services.ntp_enabled?"waiting":"off";}
bool pixlite_api_ready(void) {return fixture_auto_reads;}
bool pixlite_https_supported(void) {return true;}

#include "../main/panel_osc.c"
static const char *fixture_osc_id;
static unsigned fixture_osc_generation;
bool panel_osc_receive(const char *ip, char id[PROFILE_CUE_ID_BYTES], unsigned *generation)
{
    const char *input = fixture_osc_id;
    fixture_osc_id = NULL;
    if (!ip || !id || !input) return false;
    strcpy(id, input);
    *generation = fixture_osc_generation;
    return true;
}
bool panel_osc_generation_matches(unsigned generation) { return generation == fixture_osc_generation; }
#define PANEL_OSC_UI_TEST
#include "../main/main.c"
#include "../main/panel_colour_ui.c"
#include "../main/panel_services_ui.c"
static lv_color_t frame[480 * 480];
static lv_color_t draw_buffer[480 * 30];
static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *buffer) {
    const int width = lv_area_get_width(area);
    for (int y = area->y1; y <= area->y2; y++)
        memcpy(frame + y * 480 + area->x1, buffer + (y - area->y1) * width, width * sizeof(lv_color_t));
    lv_disp_flush_ready(driver);
}

static lv_indev_data_t sample;
static lv_indev_t *pointer;
static void read_touch(lv_indev_drv_t *driver, lv_indev_data_t *data) { *data = sample; }
static void touch(int x, int y, bool pressed) {
    sample.point = (lv_point_t){x, y};
    sample.state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    lv_tick_inc(12);
    lv_indev_read_timer_cb(pointer->driver->read_timer);
}
static void finish_motion(void) { lv_tick_inc(250); lv_anim_refr_now(); lv_refr_now(lv_disp_get_default()); }
static void label_is(lv_obj_t *label, const char *text) { if(strcmp(lv_label_get_text(label), text) != 0) { fprintf(stderr,"label mismatch: expected %s, actual %s\n",text,lv_label_get_text(label)); exit(1); } }

static void tap_widget(lv_obj_t *object)
{
    lv_obj_update_layout(object);
    assert(!lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN) && !lv_obj_has_state(object, LV_STATE_DISABLED));
    lv_area_t bounds;
    lv_obj_get_coords(object, &bounds);
    assert(bounds.x1 >= 0 && bounds.y1 >= 0 && bounds.x2 < 480 && bounds.y2 < 480);
    const int x = (bounds.x1 + bounds.x2) / 2, y = (bounds.y1 + bounds.y2) / 2;
    touch(x, y, true);
    touch(x, y, false);
}

static void assert_primary_style(lv_obj_t *button, bool enabled)
{
    lv_obj_update_layout(button);
    const lv_color_t background = lv_obj_get_style_bg_color(button, LV_PART_MAIN);
    const lv_color_t text = lv_obj_get_style_text_color(button, LV_PART_MAIN);
    assert(lv_obj_has_state(button, LV_STATE_DISABLED) != enabled);
    if (enabled) {
        assert(background.full == lv_color_hex(PANEL_ORANGE).full);
        assert(text.full == lv_color_hex(0x151515).full);
    } else {
        assert(background.full != lv_color_hex(PANEL_ORANGE).full);
        assert(text.full == lv_color_hex(PANEL_MUTED).full);
    }
}

static void assert_header_bounds(lv_obj_t *button)
{
    lv_obj_update_layout(button);
    lv_area_t bounds; lv_obj_get_coords(button, &bounds);
    assert(bounds.x1 == 368 && bounds.x2 == 463 && bounds.y1 == 4 && bounds.y2 == 47);
}

static void assert_footer_pair(lv_obj_t *left, lv_obj_t *right)
{
    lv_obj_update_layout(left); lv_obj_update_layout(right);
    lv_area_t a, b; lv_obj_get_coords(left, &a); lv_obj_get_coords(right, &b);
    assert(a.x1 == 16 && b.x2 == 463 && b.x1 - a.x2 - 1 == 12);
    assert(a.y1 == b.y1 && a.y2 == b.y2 && a.y2 == 463 && a.y2 - a.y1 + 1 == 48);
    assert(a.x2 - a.x1 == b.x2 - b.x1);
}

static void tap_more_or_back(void)
{
    sync_navigation();
    if (visible(more.surface) || visible(admin.surface)) { touch(408,34,true); touch(408,34,false); }
    else tap_widget(navigation.buttons[NAV_MORE]);
}

static lv_obj_t *media_selected_action(bool play)
{
    assert(!media.choosing_binding);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(media.list); ++i) {
        lv_obj_t *row = lv_obj_get_child(media.list, i);
        if (lv_obj_has_state(row, LV_STATE_CHECKED)) return lv_obj_get_child(row, play ? 2 : 1);
    }
    assert(false); return NULL;
}

static void assert_media_placeholder(const char *caption)
{
    assert(lv_obj_get_child_cnt(media.list) == 1);
    lv_obj_t *placeholder = lv_obj_get_child(media.list, 0);
    assert(lv_obj_check_type(placeholder, &lv_label_class));
    assert(!lv_obj_has_flag(placeholder, LV_OBJ_FLAG_CLICKABLE));
    label_is(placeholder, caption);
    assert(lv_obj_has_state(media.play, LV_STATE_DISABLED));
}

static void assert_media_layout(void)
{
    lv_obj_update_layout(media.surface);
    lv_area_t list, status, output, repeat, play, scenes, playlists, previous, next;
    lv_obj_get_coords(media.list, &list);
    lv_obj_get_coords(media.status, &status);
    lv_obj_get_coords(media.output, &output);
    lv_obj_get_coords(media.repeat, &repeat);
    lv_obj_get_coords(media.play, &play);
    lv_obj_get_coords(media.scenes, &scenes);
    lv_obj_get_coords(media.playlists, &playlists);
    lv_obj_get_coords(media.previous, &previous);
    lv_obj_get_coords(media.next, &next);
    assert(list.y2 < status.y1 && status.y2 < play.y1 && play.y2 < 420);
    if (media.choosing_binding) assert(repeat.x2 < play.x1 && play.x2 < 480);
    else assert(lv_obj_has_flag(media.repeat, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(media.play, LV_OBJ_FLAG_HIDDEN));
    assert(scenes.x2 < playlists.x1 && playlists.x2 < previous.x1 && previous.x2 < next.x1);
    assert(next.y2 < list.y1 && next.x2 < 480 && lv_obj_get_height(media.list) == 152);
    assert(!lv_obj_has_flag(media.surface, LV_OBJ_FLAG_SCROLLABLE));
    lv_point_t text;
    lv_txt_get_size(&text, lv_label_get_text(media.status), lv_obj_get_style_text_font(media.status, 0),
        lv_obj_get_style_text_letter_space(media.status, 0), lv_obj_get_style_text_line_space(media.status, 0),
        lv_obj_get_content_width(media.status), LV_TEXT_FLAG_NONE);
    assert(text.y <= lv_obj_get_content_height(media.status));
    lv_obj_t *actions[] = {media.output, media.repeat, media.play};
    for (size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i) {
        if (lv_obj_has_flag(actions[i], LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t button, caption;
        lv_obj_get_coords(actions[i], &button);
        lv_obj_get_coords(lv_obj_get_child(actions[i], 0), &caption);
        assert(caption.x1 >= button.x1 && caption.x2 <= button.x2 &&
               caption.y1 >= button.y1 && caption.y2 <= button.y2);
    }
}

static void finish_colour_fixture(void)
{
    assert(pending_verification == read_worker);
    pending_verification = NULL;
    read_worker(NULL);
    panel_colour_ui_poll();
    lv_obj_update_layout(colour_ui.surface);
}

static void save_native_frame(const char *name);

static void connected_ethernet_fixture(void)
{
    fixture_link = true;
    fixture_ip = "192.0.2.10";
    fixture_mask = 0xffffff00;
    for (lv_timer_t *timer = lv_timer_get_next(NULL); timer; timer = lv_timer_get_next(timer)) {
        if (timer->timer_cb == update_ethernet_status) {
            update_ethernet_status(timer);
            return;
        }
    }
    assert(false);
}

static void test_navigation_layout(void)
{
    const unsigned original_count = cue_ui->profile.controller_count;
    const unsigned original_colour = cue_ui->profile.colour_page_enabled;
    const profile_controller_t original_first = cue_ui->profile.controllers[0];
    const profile_controller_t original_second = cue_ui->profile.controllers[1];
    cue_ui->profile.controllers[1] = cue_ui->profile.controllers[0];
    strcpy(cue_ui->profile.controllers[1].mac, "02ABCDEF0002");
    char name[96];
    panel_display_name(cue_ui->profile.controllers, 2, &cue_ui->profile.controllers[0], name, sizeof(name));
    assert(strstr(name, "[0001]") && !strstr(name, "192."));
    strcpy(cue_ui->profile.controllers[1].mac, "02ABCDAA0001");
    panel_display_name(cue_ui->profile.controllers, 2, &cue_ui->profile.controllers[0], name, sizeof(name));
    assert(strstr(name, "[EF0001]"));
    cue_ui->profile.controller_count = 2;
    strcpy(cue_ui->profile.controllers[1].mac, "02ABCDEF0002");
    for (unsigned i = 0; i < 2; ++i) {
        memset(cue_ui->profile.controllers[i].model, 'W', 63);
        cue_ui->profile.controllers[i].model[63] = 0;
    }
    open_devices(NULL);
    sync_navigation();
    lv_obj_update_layout(devices.surface);
    for (unsigned i = 0; i < 2; ++i) {
        lv_obj_t *row = lv_obj_get_child(devices.list, i);
        lv_obj_t *label = lv_obj_get_child(row, 0);
        lv_area_t name_area, status_area, row_area;
        lv_obj_get_coords(label, &name_area);
        lv_obj_get_coords(lv_obj_get_child(row, 1), &status_area);
        lv_obj_get_coords(row, &row_area);
        char prefix[8]; snprintf(prefix, sizeof(prefix), "[000%u]", i + 1);
        assert(strncmp(lv_label_get_text(label), prefix, 6) == 0);
        assert(strstr(lv_label_get_text(label), "WWWW") && strstr(lv_label_get_text(label), "..."));
        assert(name_area.y2 < status_area.y1 && status_area.y2 <= row_area.y2);
    }
    save_native_frame("native-long-controller-names");
    lv_obj_t *bounded_label = lv_obj_get_child(lv_obj_get_child(devices.list, 0), 0);
    char utf8_name[81];
    for (unsigned i = 0; i < 40; ++i) { utf8_name[i * 2] = (char)0xc3; utf8_name[i * 2 + 1] = (char)0xa9; }
    utf8_name[80] = 0;
    panel_caption(bounded_label, utf8_name, 130);
    const char *shortened = lv_label_get_text(bounded_label);
    const size_t visible_bytes = strlen(shortened) - 3;
    assert(visible_bytes > 0 && visible_bytes < 80 && visible_bytes % 2 == 0 && !strcmp(shortened + visible_bytes, "..."));
    assert(!memcmp(shortened, utf8_name, visible_bytes));
    char longest_caption[96]; memset(longest_caption, 'W', 95); longest_caption[95] = 0;
    panel_caption(bounded_label, longest_caption, 130);
    assert(strlen(lv_label_get_text(bounded_label)) < sizeof(longest_caption));
    close_devices();
    cue_ui->profile.controllers[0] = original_first;
    cue_ui->profile.controllers[1] = original_second;
    for (unsigned count = 1; count <= 2; ++count) for (unsigned colour = 0; colour <= 1; ++colour) {
        cue_ui->profile.controller_count = count;
        cue_ui->profile.colour_page_enabled = colour;
        sync_navigation(); lv_obj_update_layout(navigation.bar);
        assert(visible(navigation.bar));
        assert(visible(navigation.buttons[NAV_DEVICES]) == (count > 1));
        assert(visible(navigation.buttons[NAV_COLOUR]) == (colour != 0));
        int edge = 0;
        for (unsigned i = 0; i < NAV_COUNT; ++i) if (visible(navigation.buttons[i])) {
            lv_area_t bounds; lv_obj_get_coords(navigation.buttons[i], &bounds);
            assert(bounds.x1 == edge && bounds.y1 == 420 && bounds.y2 == 479);
            edge = bounds.x2 + 1;
            assert(navigation_icons[i]->header.w == 24 && navigation_icons[i]->header.h == 24);
        }
        assert(edge == 480 && !pending_verification && !colour_calls);
        if (count == 1 && !colour) save_native_frame("native-navigation-three");
        if (count == 2 && !colour) save_native_frame("native-navigation-four");
        if (count == 2 && colour) save_native_frame("native-navigation-five");
    }
    char original_label[PROFILE_LABEL_BYTES];
    profile_cue_t *long_cue = &cue_ui->profile.pages[cue_ui->index].cues[0];
    strcpy(original_label, long_cue->label);
    strcpy(long_cue->label, "Architectural scene name");
    render_cue_page(); lv_obj_update_layout(cue_ui->grid);
    lv_obj_t *cue_label = lv_obj_get_child(cue_ui->buttons[0], 1);
    lv_area_t tile_bounds, text_bounds;
    lv_obj_get_coords(cue_ui->buttons[0], &tile_bounds);
    lv_obj_get_coords(cue_label, &text_bounds);
    assert(text_bounds.x1 >= tile_bounds.x1 && text_bounds.x2 <= tile_bounds.x2);
    assert(text_bounds.y1 >= tile_bounds.y1 && text_bounds.y2 <= tile_bounds.y2);
    save_native_frame("native-long-cue-names");
    strcpy(long_cue->label, original_label);
    render_cue_page();
    cue_playback.pending = true; sync_navigation();
    assert(!visible(navigation.bar));
    lv_event_send(navigation.buttons[NAV_CONTROLS], LV_EVENT_SHORT_CLICKED, NULL);
    assert(!media_is_open() && !pending_verification && !colour_calls);
    cue_playback.pending = false;
    cue_ui->profile.controller_count = original_count;
    cue_ui->profile.colour_page_enabled = original_colour;
    cue_ui->profile.controllers[1] = original_second;
    sync_navigation();
}

static void network_editor_value(const char *text)
{
    for(unsigned i=0;i<4;++i){char part[4]={0};unsigned used=0;while(*text && *text!='.'){if(used<3)part[used++]=*text;++text;}if(*text=='.')++text;lv_textarea_set_text(network.ipv4.octets[i],part);}
}

static void finish_colour_output(void)
{
    assert(pending_verification == output_worker);
    pending_verification = NULL;
    output_worker(NULL);
    panel_colour_ui_poll();
}

static void change_colour_slider(lv_obj_t *slider, unsigned value)
{
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    lv_event_send(slider, LV_EVENT_VALUE_CHANGED, NULL);
}

static void test_colour_page(void)
{
    connected_ethernet_fixture();
    cue_ui->profile.controller_count = 1;
    cue_ui->profile.controllers[0] = (profile_controller_t){.mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "PixLite Mk3"};
    cue_ui->profile.white_orders[0] = PROFILE_WHITE_COOL_WARM;
    cue_ui->profile.colour_presets[0] = 0x123457;
    fixture_playback_enabled = fixture_link = true;
    show_setup(false);
    render_cue_page();
    test_navigation_layout();
    open_colour(NULL);
    assert(panel_colour_ui_is_open() && !colour_ui.apply && !colour_ui.valid && !colour_calls);
    finish_colour_fixture();
    assert(colour_ui.valid && colour_layout_reads == 1 && !colour_calls && !pending_verification);
    label_is(colour_ui.labels[3], "Warm white (X)");
    label_is(colour_ui.labels[4], "Cold white (W)");
    assert(strstr(lv_dropdown_get_options(colour_ui.targets), "All Controllers") == NULL);
    save_native_frame("native-live-colour");

    change_colour_slider(colour_ui.sliders[3], 27);
    assert(pending_verification == output_worker && !cue_playback.pending && !colour_calls);
    label_is(colour_ui.message, "Applying colour...");
    change_colour_slider(colour_ui.sliders[3], 32);
    change_colour_slider(colour_ui.sliders[4], 93);
    assert(colour_ui.colour_pending && !colour_calls);
    finish_colour_output();
    assert(colour_calls == 1 && dispatched_colour.values[4] == 27 && !pending_verification);
    lv_tick_inc(130);
    panel_colour_ui_poll();
    finish_colour_output();
    assert(colour_calls == 2 && dispatched_colour.values[3] == 93 && dispatched_colour.values[4] == 32);
    label_is(colour_ui.message, "Colour applied");
    assert(colour_ui.valid && !pending_verification);

    tap_widget(colour_ui.fine_button);
    assert(panel_colour_ui_modal() && !pending_verification);
    lv_dropdown_set_selected(colour_ui.precision, 1);
    lv_event_send(colour_ui.precision, LV_EVENT_VALUE_CHANGED, NULL);
    assert(!pending_verification && colour_ui.bits == 16);
    lv_tick_inc(130);
    change_colour_slider(colour_ui.sliders[0], 40001);
    finish_colour_output();
    assert(dispatched_colour.colour_16bit && dispatched_colour.values[0] == 40001);
    label_is(colour_ui.fine_message, "Colour applied");
    fine_changed(NULL);
    assert(!panel_colour_ui_modal() && !pending_verification);

    assert(!live_calls && !pending_verification);

    lv_tick_inc(130);
    change_colour_slider(colour_ui.level, 20000);
    change_colour_slider(colour_ui.level, 30000);
    fixture_playback_result = PIXLITE_PLAY_UNKNOWN;
    finish_colour_output();
    assert(!colour_ui.valid && !colour_ui.colour_pending && !pending_verification);
    label_is(colour_ui.message, "Colour could not be confirmed. Refresh.");
    fixture_playback_result = PIXLITE_PLAY_VERIFIED;
    refresh(NULL);
    finish_colour_fixture();
    lv_tick_inc(130);
    change_colour_slider(colour_ui.level, 40000);
    assert(pending_verification == output_worker);
    const unsigned before_close = colour_calls;
    panel_colour_ui_close();
    finish_colour_output();
    assert(colour_calls == before_close && !pending_verification);

    cue_ui->profile.controller_count = 2;
    cue_ui->profile.controllers[1] = (profile_controller_t){.mac = "02ABCDEF0002", .ip = "192.0.2.45", .model = "Second PixLite"};
    cue_ui->profile.white_orders[1] = PROFILE_WHITE_WARM_COOL;
    fixture_group_mixed = 5;
    fixture_live_colour_group = true;
    snprintf(operator_target, sizeof(operator_target), "%s", cue_ui->profile.controllers[1].mac);
    open_colour(NULL);
    finish_colour_fixture();
    assert(strstr(lv_dropdown_get_options(colour_ui.targets), "All Controllers"));
    assert(lv_dropdown_get_selected(colour_ui.targets) == 2 && !panel_colour_ui_selected_mac());
    assert(colour_ui.valid && colour_ui.layout.channels == 5 && !fixture_live_group_writes && !pending_verification);
    label_is(colour_ui.labels[3], "White (W)");
    change_colour_slider(colour_ui.sliders[3], 107);
    change_colour_slider(colour_ui.sliders[4], 118);
    finish_colour_output();
    assert(fixture_live_group_writes == 2);
    assert(fixture_live_group_values[0].layout.channels == 3 && fixture_live_group_values[0].values[3] == 0);
    assert(fixture_live_group_values[1].layout.channels == 5 && fixture_live_group_values[1].values[3] == 107);
    assert(colour_ui.colour_pending && !pending_verification);
    fixture_live_group_writes = 0;
    lv_tick_inc(130);
    panel_colour_ui_poll();
    finish_colour_output();
    assert(fixture_live_group_writes == 2 && fixture_live_group_values[1].values[4] == 118);
    assert(!live_calls && !pending_verification);

    fixture_live_group_writes = 0;
    fixture_group_mixed = 4; /* A member layout changed since the group was selected. */
    lv_tick_inc(130);
    change_colour_slider(colour_ui.sliders[3], 108);
    finish_colour_output();
    assert(!fixture_live_group_writes && !colour_ui.colour_pending && !colour_ui.valid);
    label_is(colour_ui.message, "Colour confirmed on 0 of 2. Refresh.");
    panel_colour_ui_close();
    fixture_group_mixed = 0;
    cue_ui->profile.controller_count = PROFILE_MAX_CONTROLLERS;
    for (unsigned index = 2; index < PROFILE_MAX_CONTROLLERS; ++index) {
        profile_controller_t *controller = &cue_ui->profile.controllers[index];
        snprintf(controller->mac, sizeof(controller->mac), "02ABCDEF%04X", index + 1);
        snprintf(controller->ip, sizeof(controller->ip), "192.0.2.%u", 44 + index);
        snprintf(controller->model, sizeof(controller->model), "Saved controller %u", index + 1);
    }
    lv_mem_monitor_t first, last;
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
        open_devices(NULL);
        open_colour(NULL);
        finish_colour_fixture();
        assert(colour_ui.valid && strstr(lv_dropdown_get_options(colour_ui.targets), "All Controllers"));
        panel_colour_ui_close();
        finish_motion();
        if (!attempt) lv_mem_monitor(&first);
    }
    lv_mem_monitor(&last);
    assert(lv_mem_test() == LV_RES_OK && last.used_cnt <= first.used_cnt && last.free_size >= first.free_size);

    open_colour(NULL);
    finish_colour_fixture();
    fixture_live_colour_group = false;
    // Select the second controller so a stale group or fallback to the first controller fails.
    fixture_single_colour_target = &cue_ui->profile.controllers[1];
    fixture_catalogue_mac = fixture_single_colour_target->mac;
    lv_dropdown_set_selected(colour_ui.targets, 1);
    lv_event_send(colour_ui.targets, LV_EVENT_VALUE_CHANGED, NULL);
    finish_colour_fixture();
    assert(strcmp(panel_colour_ui_selected_mac(), fixture_single_colour_target->mac) == 0);
    const unsigned before_drag = colour_calls;
    lv_obj_update_layout(colour_ui.wheel);
    lv_area_t wheel;
    lv_obj_get_coords(colour_ui.wheel, &wheel);
    const int x = wheel.x1 + WHEEL_SIZE / 2, y = wheel.y1 + WHEEL_SIZE / 2;
    touch(x, y - WHEEL_RADIUS, true);
    assert(colour_ui.values[0] && !colour_ui.values[1] && !colour_ui.values[2]);
    assert(pending_verification == output_worker);
    touch(x, y + WHEEL_RADIUS, true);
    touch(x, y + WHEEL_RADIUS, false);
    assert(!colour_ui.values[0] && colour_ui.values[1] && colour_ui.values[2] && colour_ui.colour_pending);
    finish_colour_output();
    lv_tick_inc(130);
    panel_colour_ui_poll();
    finish_colour_output();
    assert(colour_calls == before_drag + 2);
    assert(!dispatched_colour.values[0] && dispatched_colour.values[1] && dispatched_colour.values[2]);

    const unsigned before_refresh = colour_calls;
    lv_tick_inc(31000);
    panel_colour_ui_poll();
    label_is(colour_ui.message, "Readback expired. Tap the wheel to refresh.");
    touch(x, y - WHEEL_RADIUS, true);
    assert(pending_verification == read_worker && colour_calls == before_refresh);
    finish_colour_fixture();
    touch(x, y - WHEEL_RADIUS, true);
    touch(x, y - WHEEL_RADIUS, false);
    assert(!pending_verification && !colour_ui.values[0] && colour_ui.values[1] && colour_ui.values[2]);
    touch(x, y - WHEEL_RADIUS, true);
    touch(x, y - WHEEL_RADIUS, false);
    assert(colour_ui.values[0] && pending_verification == output_worker);
    finish_colour_output();
    assert(colour_calls == before_refresh + 1);

    // An Ethernet reconnect and a failed refresh must leave the wheel able to recover.
    fixture_link = false;
    panel_colour_ui_poll();
    touch(x, y - WHEEL_RADIUS, true);
    touch(x, y - WHEEL_RADIUS, false);
    assert(!pending_verification && colour_calls == before_refresh + 1);
    fixture_link = true;
    panel_colour_ui_poll();
    fixture_colour_result = PIXLITE_VERIFY_BUSY;
    touch(x, y - WHEEL_RADIUS, true);
    touch(x, y - WHEEL_RADIUS, false);
    assert(pending_verification == read_worker);
    finish_colour_fixture();
    assert(!colour_ui.valid && !pending_verification);

    fixture_colour_result = PIXLITE_VERIFY_OK;
    touch(x, y + WHEEL_RADIUS, true);
    assert(pending_verification == read_worker);
    finish_colour_fixture();
    touch(x, y + WHEEL_RADIUS, true);
    touch(x, y + WHEEL_RADIUS, false);
    assert(colour_ui.valid && colour_ui.values[0] && !pending_verification && colour_calls == before_refresh + 1);
    lv_tick_inc(130);
    touch(x, y + WHEEL_RADIUS, true);
    touch(x, y + WHEEL_RADIUS, false);
    assert(!colour_ui.values[0] && pending_verification == output_worker);
    finish_colour_output();
    assert(colour_calls == before_refresh + 2);
    panel_colour_ui_close();
    puts("Live colour isolates the selected controller after reconnect, coalesces edits, cancels uncertain output and checks mixed layouts.");
}

static void finish_observer_fixture(void)
{
    assert(pending_verification == observe_controller);
    pending_verification = NULL;
    fixture_catalogue_mac = observer.job.controller.mac;
    observe_controller(NULL);
    poll_controllers();
    lv_obj_update_layout(cue_ui->grid);
}

static void test_controller_observer(void)
{
    cue_ui->index = 0;
    cue_ui->profile.controller_count = 2;
    cue_ui->profile.controllers[0] = (profile_controller_t){.mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "First Mk3"};
    cue_ui->profile.controllers[1] = (profile_controller_t){.mac = "02ABCDEF0002", .ip = "192.0.2.45", .model = "Second Mk3"};
    cue_ui->profile.playback_count = 2;
    cue_ui->profile.playback[0] = (profile_cue_playback_t){.slot = 0, .mac = "02ABCDEF0001", .file = "Rainbow.scn"};
    cue_ui->profile.playback[1] = (profile_cue_playback_t){.slot = 1, .mac = "02ABCDEF0002", .file = "Rainbow.scn"};
    render_cue_page();
    lv_obj_update_layout(cue_ui->grid);
    fixture_playback_enabled = fixture_link = true;
    poll_controllers();
    assert(!pending_verification); /* Trust/clock readiness is mandatory. */
    fixture_auto_reads = true;
    poll_controllers();
    assert(observer.job.target == 0);
    finish_observer_fixture();
    assert(observer.job.target == 1);
    finish_observer_fixture();
    assert(!pending_verification && catalogue_reads == 2 && !playback_calls);
    label_is(cue_ui->targets[0], "First Mk3");

    show_setup(false);
    finish_motion();
    /* Same filename, different controllers. A receipt alone is insufficient. */
    lv_obj_update_layout(cue_ui->grid);
    lv_area_t idle_area, playing_area;
    lv_obj_get_coords(cue_ui->targets[0], &idle_area);
    const int64_t sample_time = esp_timer_get_time() / 1000;
    const pixlite_status_t playing = {.mode="playback", .operation="File", .file="Rainbow.scn",
        .has_continuous=true, .has_count=true, .count=1};
    observer.playback[0].status = playing;
    observer.playback[0].read_at = sample_time;
    poll_controllers();
    assert(lv_obj_has_state(cue_ui->buttons[0], LV_STATE_CHECKED));
    assert(!lv_obj_has_state(cue_ui->buttons[1], LV_STATE_CHECKED));
    label_is(cue_ui->targets[0], "Playing: First Mk3");
    lv_label_set_text_static(cue_ui->status, idle_cue_status());
    save_native_frame("native-playing-cue");
    lv_obj_update_layout(cue_ui->grid);
    lv_obj_get_coords(cue_ui->targets[0], &playing_area);
    assert(idle_area.x1 == playing_area.x1 && idle_area.y1 == playing_area.y1);
    panel_observer_snapshot_t playback_report;
    assert(panel_read_observations(fixture_revision, fixture_generation, &playback_report));
    assert(playback_report.playing_slots == 1);
    assert(!playing_cue_slots(sample_time + PLAYBACK_FRESH_MS));
    observer.playback[0].status.paused = true;
    assert(!playing_cue_slots(sample_time));
    observer.playback[0].status = playing;
    observer.playback[0].status.has_error = true;
    assert(!playing_cue_slots(sample_time));
    observer.playback[0].status = playing;
    observer.playback[0].status.continuous = true;
    assert(!playing_cue_slots(sample_time));
    observer.playback[0].status = playing;
    cue_ui->profile.group_count = 1;
    cue_ui->profile.groups[0].members = 3;
    cue_ui->profile.cue_groups[0] = 1;
    strcpy(cue_ui->profile.group_files[0][0], "Rainbow.scn");
    strcpy(cue_ui->profile.group_files[0][1], "Evening.pl");
    assert(!playing_cue_slots(sample_time));
    observer.playback[1] = observer.playback[0];
    assert(playing_cue_slots(sample_time) == 2);
    strcpy(observer.playback[1].status.file, "Evening.pl");
    assert(playing_cue_slots(sample_time) == 1);
    observer.playback[1].status.mode = "live";
    assert(!playing_cue_slots(sample_time));
    cue_ui->profile.group_count = cue_ui->profile.cue_groups[0] = 0;
    memset(&cue_ui->profile.groups[0], 0, sizeof(cue_ui->profile.groups[0]));
    memset(cue_ui->profile.group_files[0], 0, sizeof(cue_ui->profile.group_files[0]));
    memset(observer.playback, 0, sizeof(observer.playback));
    poll_controllers();
    assert(!lv_obj_has_state(cue_ui->buttons[0], LV_STATE_CHECKED));
    label_is(cue_ui->targets[0], "First Mk3");
    offer_controller_action("Return to Live", &cue_ui->profile.controllers[0], PIXLITE_ACTION_LIVE, NULL, NULL, NULL);
    assert(cue_playback.pending);
    panel_demo_set(true);
    poll_cue_playback(NULL);
    assert(!cue_playback.pending && !pending_verification && lv_obj_has_flag(navigation.bar, LV_OBJ_FLAG_HIDDEN));
    label_is(cue_ui->status, "Demo mode. No output commands.");
    tap_widget(cue_ui->buttons[0]);
    label_is(cue_ui->status, "Demo: Welcome");
    assert(!cue_playback.pending && !pending_verification && !live_calls && !playback_calls);
    save_native_frame("native-demo-cues");
    panel_demo_set(false);
    poll_cue_playback(NULL);
    label_is(cue_ui->status, "Select a cue");
    assert(!cue_playback.pending && !pending_verification && !live_calls && !playback_calls);
    sync_devices_button();
    open_devices(NULL);
    assert(lv_obj_get_child_cnt(devices.list) == 2);
    label_is(devices.addresses[0], "Online");
    save_native_frame("native-controller-list");
    assert(!lv_obj_has_state(cue_ui->buttons[0], LV_STATE_DISABLED));
    lv_obj_t *original = cue_ui->buttons[0];
    fixture_link = false;
    poll_controllers();
    assert(!pending_verification && lv_obj_has_state(cue_ui->buttons[0], LV_STATE_DISABLED));
    assert(cue_ui->buttons[0] == original); /* Status updates preserve the rendered grid. */
    lv_tick_inc(3000);
    poll_controllers();
    label_is(cue_ui->targets[0], "Reconnecting");
    label_is(devices.addresses[0], "Reconnecting");
    offer_controller_action("Blocked", &cue_ui->profile.controllers[0], PIXLITE_ACTION_LIVE, NULL, NULL, NULL);
    assert(!cue_playback.pending && !pending_verification && !live_calls);
    label_is(cue_ui->status, "Ethernet disconnected");
    lv_tick_inc(12000);
    poll_controllers();
    label_is(cue_ui->targets[1], "Offline");
    label_is(devices.addresses[1], "Offline");
    panel_observer_snapshot_t observed;
    assert(panel_read_observations(fixture_revision, fixture_generation, &observed));
    assert(observed.count == 2 && observed.controllers[0].blocked && observed.controllers[1].phase == PANEL_CONNECTION_OFFLINE);
    fixture_link = true;
    offer_controller_action("Blocked", &cue_ui->profile.controllers[0], PIXLITE_ACTION_LIVE, NULL, NULL, NULL);
    label_is(cue_ui->status, "Controller offline");
    assert(!cue_playback.pending && !pending_verification && !live_calls);
    poll_controllers();
    finish_observer_fixture();
    finish_observer_fixture();
    assert(!pending_verification && lv_obj_has_state(cue_ui->buttons[0], LV_STATE_DISABLED));
    label_is(cue_ui->targets[0], "Offline");
    lv_tick_inc(2000);
    poll_controllers();
    finish_observer_fixture();
    finish_observer_fixture();
    assert(!pending_verification && !lv_obj_has_state(cue_ui->buttons[1], LV_STATE_DISABLED));
    label_is(cue_ui->targets[1], "Second Mk3");
    label_is(devices.addresses[1], "Online");
    close_devices();
    assert(cue_ui->buttons[0] == original && !playback_calls && !live_calls && !blank_calls);

    lv_tick_inc(30000);
    fixture_empty_media = true;
    poll_controllers();
    finish_observer_fixture();
    assert(cue_ui->media_missing[0] && !cue_ui->media_missing[1]);
    finish_observer_fixture();
    assert(cue_ui->media_missing[1] && cue_ui->profile.pages[0].cues[0].visible && cue_ui->profile.playback_count == 2);
    assert(panel_read_observations(fixture_revision, fixture_generation, &observed));
    assert(observed.missing_cues[0] && observed.missing_cues[1]);
    fixture_empty_media = false;
    lv_tick_inc(30000);
    poll_controllers();
    finish_observer_fixture();
    finish_observer_fixture();
    assert(!cue_ui->media_missing[0] && !cue_ui->media_missing[1] && cue_ui->buttons[0]);

    /* Explicit UI work cancels the reserved read without inventing an outage. */
    lv_tick_inc(5000);
    poll_controllers();
    cue_playback.pending = true;
    poll_controllers();
    const unsigned before = output_status_reads;
    finish_observer_fixture();
    assert(output_status_reads == before && !pending_verification && observer.state.entries[0].usable);
    cue_playback.pending = false;
    fixture_credential_epoch++;
    poll_controllers();
    assert(pending_verification == observe_controller);
    const unsigned catalogue_before_generation_change = catalogue_reads;
    fixture_generation++;
    finish_observer_fixture();
    assert(catalogue_reads == catalogue_before_generation_change && observer.generation == fixture_generation);
    assert(observer.job.generation == fixture_generation && pending_verification == observe_controller);
    finish_observer_fixture();
    finish_observer_fixture();
    lv_tick_inc(5000);
    poll_controllers();
    assert(pending_verification == observe_controller);
    pending_verification = NULL;
    fixture_read_mode = NULL;
    fixture_catalogue_mac = observer.job.controller.mac;
    observe_controller(NULL);
    fixture_read_mode = "playback";
    fixture_revision++;
    poll_controllers();
    assert(!pending_verification && observer.state.entries[observer.job.target].usable);
    fixture_edit_cues = true;
    fixture_cue_profile = cue_ui->profile;
    update_profile(NULL);
    poll_controllers();
    finish_observer_fixture();
    finish_observer_fixture();
    assert(!pending_verification && !playback_calls && !live_calls && !blank_calls && !intensity_applies && !intensity_releases);
    assert(panel_read_observations(fixture_revision, fixture_generation, &observed));
    assert(!panel_read_observations(fixture_revision + 1, fixture_generation, &observed));
    assert(!panel_read_observations(fixture_revision, fixture_generation + 1, &observed));
    lv_tick_inc(2001);
    assert(!panel_read_observations(fixture_revision, fixture_generation, &observed));
    puts("Native observer is read-only, fair, cancellable and generation-bound; link recovery and media restoration passed.");
}
#undef assert
#define assert(condition) do { if (!(condition)) { fprintf(stderr, "Failed line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)
static void enter_admin_fixture(void)
{
    for (const char *digit = "314159"; *digit; ++digit) {
        lv_event_send(lv_obj_get_child(admin.keys, *digit - '1'), LV_EVENT_CLICKED, NULL);
    }
    label_is(admin.pin, "******");
    lv_event_send(lv_obj_get_child(admin.keys, 11), LV_EVENT_CLICKED, NULL);
    assert(pending_verification != NULL && admin.verifying);
    label_is(admin.pin, "");
}

static void finish_admin_fixture(void)
{
    void (*worker)(void *) = pending_verification;
    pending_verification = NULL;
    worker(NULL);
    admin_poll(NULL);
}

static lv_obj_t *admin_section_button(unsigned section)
{
    assert(admin.menu && section < sizeof(admin_sections) / sizeof(admin_sections[0]));
    return lv_obj_get_child(admin.menu, section);
}

static void tap_admin_section(unsigned section)
{
    lv_obj_t *row = admin_section_button(section);
    assert(row);
    tap_widget(row);
}

static void sign_in_admin_fixture(void)
{
    open_admin(NULL);
    enter_admin_fixture();
    finish_admin_fixture();
    assert(admin.generation == fixture_generation && admin.menu && lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN));
}

static void complete_discovery_fixture(void)
{
    assert(pending_verification == scan_device_roster);
    pending_verification = NULL;
    scan_device_roster(NULL);
    poll_device_scan();
}

static void test_native_pixlite_commissioning(void)
{
    assert(visible(setup.surface) && cue_ui->profile.controller_count == 0);
    open_admin_pixlites(NULL);
    assert(!admin_pixlites.screen && !pending_verification);
    fixture_link = true;
    fixture_ip = "192.0.2.103";
    fixture_playback_enabled = true;
    fixture_discovered = (adar_roster_t){.count = 1, .rows = {
        {.mac = "02ABCDEF0001", .ip = "192.0.2.84", .model = "PixLite A4-S Mk3"}
    }};

    assert(web_start_result == ESP_FAIL);
    lv_obj_update_layout(setup.surface);
    lv_area_t discovery, settings, network_area = setup_network_area(setup.surface);
    lv_obj_get_coords(setup.discover, &discovery);
    lv_obj_get_coords(setup.settings, &settings);
    assert(network_area.y2 < discovery.y1 && discovery.y2 < settings.y1);
    tap_widget(setup.discover);
    assert(visible(admin.surface) && !admin_pixlites.screen && !pending_verification && !fixture_scans);
    enter_admin_fixture();
    finish_admin_fixture();
    assert(admin.generation == fixture_generation && admin_pixlites.screen && !admin.menu);
    complete_discovery_fixture();
    assert(admin_pixlites.choices.count == 1 && !fixture_profile_saves);
    assert(lv_dropdown_get_selected(admin_pixlites.choice) == 1);
    assert(!lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED) && !fixture_profile_saves);
    tap_widget(admin_pixlites.add);
    assert(admin.saving && pending_verification == admin_store);
    assert(lv_dropdown_get_selected(admin_pixlites.choice) == 1);
    assert(lv_obj_has_state(admin_pixlites.choice, LV_STATE_DISABLED));
    assert(lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED));
    assert(lv_obj_has_state(admin_pixlites.scan, LV_STATE_DISABLED));
    fixture_profile_save_result = ESP_FAIL;
    finish_admin_fixture();
    update_profile(NULL);
    label_is(admin_pixlites.message, "Profile could not be stored");
    assert(lv_dropdown_get_selected(admin_pixlites.choice) == 1);
    assert(lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED));
    assert(!lv_obj_has_state(admin_pixlites.scan, LV_STATE_DISABLED));
    assert(!fixture_profile_saves);

    fixture_profile_save_result = ESP_OK;
    tap_widget(admin_pixlites.scan);
    complete_discovery_fixture();
    tap_widget(admin_pixlites.add);
    finish_admin_fixture();
    update_profile(NULL);
    assert(fixture_profile_saves == 1 && cue_ui->profile.controller_count == 1);
    assert(!strcmp(cue_ui->profile.controllers[0].mac, fixture_discovered.rows[0].mac));
    assert(!visible(setup.surface));
    label_is(admin_pixlites.message, "Saved PixLite. Browse its scenes and playlists.");

    fixture_discovered.count = 3;
    fixture_discovered.rows[1] = (profile_controller_t){
        .mac = "02ABCDEF0002", .ip = "192.0.2.84", .model = "Duplicate address"
    };
    fixture_discovered.rows[2] = (profile_controller_t){
        .mac = "02ABCDEF0003", .ip = "192.0.2.85", .model = "New PixLite"
    };
    tap_widget(admin_pixlites.scan);
    complete_discovery_fixture();
    assert(admin_pixlites.choices.count == 3);
    assert(lv_dropdown_get_selected(admin_pixlites.choice) == 0);
    assert(lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED));

    lv_dropdown_set_selected(admin_pixlites.choice, 2);
    lv_event_send(admin_pixlites.choice, LV_EVENT_VALUE_CHANGED, NULL);
    assert(lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED));
    label_is(admin_pixlites.message, "This address is in use by a different saved PixLite.");

    lv_dropdown_set_selected(admin_pixlites.choice, 3);
    lv_event_send(admin_pixlites.choice, LV_EVENT_VALUE_CHANGED, NULL);
    ++fixture_revision;
    tap_widget(admin_pixlites.add);
    assert(!admin.saving && !pending_verification && fixture_profile_saves == 1);
    back_from_admin_pixlites(NULL);
    close_admin();
    update_profile(NULL);

    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_PIXLITES);
    tap_widget(admin_pixlites.scan);
    complete_discovery_fixture();
    lv_dropdown_set_selected(admin_pixlites.choice, 1);
    lv_event_send(admin_pixlites.choice, LV_EVENT_VALUE_CHANGED, NULL);
    assert(!lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED));
    label_is(lv_obj_get_child(admin_pixlites.add, 0), "Scenes & playlists");
    tap_widget(admin_pixlites.add);
    assert(media_is_open() && pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.ready && media.catalogue.count > 0 && !playback_calls);
    puts("Native first-use ADAR and explicit adoption passed, including conflicts, stale profile and media browsing without output.");
}

static void sign_in_display_fixture(void)
{
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_DISPLAY);
    assert(!admin.menu && !lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN));
}

static void save_native_frame_now(const char *name)
{
    lv_refr_now(lv_disp_get_default());
    const char *directory = getenv("ADVATEK_TOUCH_ARTIFACT_DIR");
    if (!directory) return;
    char path[4096];
    const int count = snprintf(path, sizeof(path), "%s/%s.ppm", directory, name);
    assert(count > 0 && (size_t)count < sizeof(path));
    FILE *existing = fopen(path, "rb");
    assert(!existing);
    FILE *output = fopen(path, "wb");
    assert(output && fprintf(output, "P6\n480 480\n255\n") > 0);
    for (size_t i = 0; i < 480 * 480; ++i) {
        const uint32_t colour = lv_color_to32(frame[i]);
        const unsigned char pixel[] = {colour >> 16, colour >> 8, colour};
        assert(fwrite(pixel, 1, sizeof(pixel), output) == sizeof(pixel));
    }
    assert(fclose(output) == 0);
}

static void save_native_frame(const char *name)
{
    finish_motion();
    if (!getenv("ADVATEK_TOUCH_ARTIFACT_DIR")) return;
    save_native_frame_now(name);
}

static void test_page_transitions(void)
{
    static lv_color_t underneath[160 * 52];
    const unsigned destinations[] = {NAV_MORE, NAV_DEVICES, NAV_CONTROLS};
    for (unsigned i=0;i<3;++i) {
        lv_event_send(navigation.buttons[destinations[i]],LV_EVENT_SHORT_CLICKED,NULL);
        for (unsigned step=0;step<3;++step) {
            if(step){lv_tick_inc(40);lv_anim_refr_now();}
            lv_obj_add_flag(cue_logo.image,LV_OBJ_FLAG_HIDDEN);
            lv_refr_now(lv_disp_get_default());
            for(unsigned y=0;y<52;++y)memcpy(underneath+y*160,frame+y*480,160*sizeof(lv_color_t));
            lv_obj_clear_flag(cue_logo.image,LV_OBJ_FLAG_HIDDEN);
            lv_refr_now(lv_disp_get_default());
            unsigned differences=0;
            for(unsigned y=0;y<52;++y)for(unsigned x=0;x<160;++x)
                differences+=underneath[y*160+x].full!=frame[y*480+x].full;
            char name[64];snprintf(name,sizeof(name),"native-page-%u-%ums",i,step*40);save_native_frame_now(name);
            printf("Page %u at %ums: %u exposed logo pixels.\n",i,step*40,differences);
            assert(!differences);
            lv_area_t bar;lv_obj_get_coords(navigation.bar,&bar);assert(bar.y1==420 && bar.y2==479);
        }
    }
    /* Rapid navigation must not leave a hidden page's animation on a later visit. */
    for(unsigned i=0;i<20;++i) {
        lv_event_send(navigation.buttons[i%2?NAV_MORE:NAV_DEVICES],LV_EVENT_SHORT_CLICKED,NULL);
        lv_tick_inc(20);lv_anim_refr_now();
    }
    lv_event_send(navigation.buttons[NAV_CUES],LV_EVENT_SHORT_CLICKED,NULL);
    if(pending_verification){
        void (*worker)(void *)=pending_verification;pending_verification=NULL;
        worker(NULL);poll_media();
    }
    finish_motion();
    assert(visible(cue_logo.image) && !visible(more.surface) && !visible(devices.surface) && !media_is_open());
    assert(!playback_calls && !live_calls && !blank_calls && !intensity_applies && !colour_calls);
    puts("Page transitions occlude the Cues logo at start and during motion, preserve stationary navigation and send no output.");
}

static void test_factory_reset(bool write_error)
{
    open_factory_reset(NULL);
    assert(!factory_reset.screen && !fixture_reset_requests);
    sign_in_admin_fixture();
    assert(admin_section_button(ADMIN_MENU_RESET) && admin_section_button(ADMIN_MENU_DISPLAY));
    save_native_frame(write_error ? "native-reset-admin-error" : "native-reset-admin");
    fixture_writes_allowed = false;
    tap_admin_section(ADMIN_MENU_RESET);
    assert(!factory_reset.screen && admin.menu);
    fixture_writes_allowed = true;
    tap_admin_section(ADMIN_MENU_RESET);
    assert(factory_reset.screen && lv_obj_has_state(factory_reset.confirm, LV_STATE_DISABLED));
    confirm_factory_reset(NULL);
    assert(!pending_verification && !fixture_reset_requests);
    save_native_frame(write_error ? "native-reset-warning-error" : "native-reset-warning");
    tap_widget(factory_reset.cancel);
    assert(!factory_reset.screen && admin.menu && admin.generation == fixture_generation && !fixture_reset_requests);
    lv_mem_monitor_t free_before, free_after;
    finish_motion();
    lv_mem_monitor(&free_before);
    for (unsigned i = 0; i < 20; ++i) {
        tap_admin_section(ADMIN_MENU_RESET);
        tap_widget(factory_reset.cancel);
        finish_motion();
    }
    lv_mem_monitor(&free_after);
    assert(free_after.used_cnt == free_before.used_cnt && lv_mem_test() == LV_RES_OK);
    tap_admin_section(ADMIN_MENU_RESET);
    lv_obj_add_state(factory_reset.acknowledge, LV_STATE_CHECKED);
    lv_event_send(factory_reset.acknowledge, LV_EVENT_VALUE_CHANGED, NULL);
    lv_tick_inc(CUE_REMOVAL_MS);
    confirm_factory_reset(NULL);
    admin_poll(NULL);
    assert(!factory_reset.screen && !pending_verification && !fixture_reset_requests);
    tap_admin_section(ADMIN_MENU_RESET);
    ++fixture_revision;
    confirm_factory_reset(NULL);admin_poll(NULL);
    assert(!factory_reset.screen && !fixture_reset_requests);
    close_admin();sign_in_admin_fixture();tap_admin_section(ADMIN_MENU_RESET);
    ++fixture_generation;
    confirm_factory_reset(NULL);admin_poll(NULL);
    assert(!factory_reset.screen && !fixture_reset_requests);
    sign_in_admin_fixture();tap_admin_section(ADMIN_MENU_RESET);
    lv_obj_add_state(factory_reset.acknowledge, LV_STATE_CHECKED);
    lv_event_send(factory_reset.acknowledge, LV_EVENT_VALUE_CHANGED, NULL);
    assert(!lv_obj_has_state(factory_reset.confirm, LV_STATE_DISABLED));
    assert(panel_network_reserve());
    confirm_factory_reset(NULL);
    assert(!factory_reset.working && !fixture_reset_requests);
    panel_network_release();
    assert_footer_pair(factory_reset.cancel, factory_reset.confirm);
    lv_obj_update_layout(factory_reset.screen);
    lv_area_t yes, no, checkbox;
    lv_obj_get_coords(factory_reset.confirm, &yes);
    lv_obj_get_coords(factory_reset.cancel, &no);
    lv_obj_get_coords(factory_reset.acknowledge, &checkbox);
    assert(yes.x1 > no.x2 && yes.y1 == no.y1 && checkbox.y2 < yes.y1);
    assert(factory_reset.screen->coords.x2 < 480 && factory_reset.screen->coords.y2 < 480);
    save_native_frame(write_error ? "native-reset-confirm-error" : "native-reset-confirm");
    fixture_reset_result = write_error ? ESP_FAIL : ESP_OK;
    tap_widget(factory_reset.confirm);
    assert(factory_reset.working && pending_verification && !fixture_reset_requests);
    confirm_factory_reset(NULL);
    assert(!fixture_reset_requests);
    finish_admin_fixture();
    assert(fixture_reset_requests == 1 && fixture_quiesced && !panel_network_reserve());
    assert(fixture_restarts == (write_error ? 0 : 1));
    assert(!playback_calls && !live_calls && !blank_calls && !intensity_applies && !colour_calls && !fixture_profile_saves);
    if (write_error) {
        save_native_frame("native-reset-uncertain");
        lv_mem_monitor_t before, after;
        lv_mem_monitor(&before);
        for (unsigned i = 0; i < 20; ++i) admin_poll(NULL);
        lv_mem_monitor(&after);
        assert(before.free_size == after.free_size);
        assert(lv_obj_has_state(factory_reset.cancel, LV_STATE_DISABLED));
        tap_widget(factory_reset.confirm);
        assert(fixture_restarts == 1 && fixture_reset_requests == 1);
    }
    admin_poll(NULL);
    assert(fixture_restarts == 1 && fixture_reset_requests == 1);
    puts("Native factory reset: authentication, acknowledgement, cancellation, expiry, revision/generation, busy lease, one-shot restart and zero output passed.");
}

static void test_native_language(void)
{
    open_admin_language(NULL);assert(!admin.language.screen);
    sign_in_admin_fixture();tap_admin_section(ADMIN_MENU_LANGUAGE);assert(admin.language.screen);
    save_native_frame("native-language-choice");
    tap_widget(admin.language.rows[1]);assert(!fixture_profile_saves && panel_language_current()==0);
    tap_widget(lv_obj_get_child(admin.language.screen,3));
    assert(!admin.language.screen && admin.menu && admin.generation == fixture_generation && !fixture_profile_saves);
    tap_admin_section(ADMIN_MENU_LANGUAGE);assert(admin.language.screen);tap_widget(admin.language.rows[1]);tap_widget(admin.language.save);assert(admin.saving);
    finish_admin_fixture();update_profile(NULL);assert(fixture_language==1 && panel_language_current()==1 && fixture_profile_saves==1);
    assert(admin.menu && admin.generation == fixture_generation && !fixture_accent);
    label_is(admin.title,"Administration");
    save_native_frame("native-admin-french");
    lv_obj_t *content=lv_label_create(admin.surface);lv_label_set_text(content,"Back");
    panel_language_apply(2);label_is(content,"Back");panel_language_apply(1);label_is(content,"Back");lv_obj_del(content);
    lv_font_glyph_dsc_t glyph;assert(lv_font_get_glyph_dsc(panel_font(16),&glyph,0xe9,0) && glyph.box_w>0);
    assert(lv_font_get_glyph_dsc(panel_font(20),&glyph,0xf1,0) && glyph.box_w>0);
    tap_admin_section(ADMIN_MENU_LANGUAGE);tap_widget(admin.language.rows[2]);tap_widget(admin.language.save);finish_admin_fixture();update_profile(NULL);
    assert(fixture_language==2 && panel_language_current()==2 && fixture_profile_saves==2);
    label_is(admin.title,"Administraci\xC3\xB3n");save_native_frame("native-admin-spanish");
    close_admin();save_native_frame("native-cues-spanish");sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_SLEEP);assert(admin.sleep.screen);
    tap_widget(admin.sleep.title);save_native_frame("native-keyboard-spanish");tap_widget(admin.sleep.back);
    lv_mem_monitor_t before,after;panel_language_apply(1);panel_language_apply(2);finish_motion();lv_mem_monitor(&before);
    for(unsigned i=0;i<20;++i){panel_language_apply(i%2?2:1);finish_motion();}
    lv_mem_monitor(&after);printf("Language heap: %u/%u free, %u/%u live blocks.\n",(unsigned)before.free_size,(unsigned)after.free_size,(unsigned)before.used_cnt,(unsigned)after.used_cnt);
    /* Text reallocations may recover block padding. They must not consume
       additional pool space or retain more live allocations. */
    assert(after.free_size>=before.free_size && after.used_cnt<=before.used_cnt);assert(!panel_language_overflows());
    tap_admin_section(ADMIN_MENU_LANGUAGE);tap_widget(admin.language.rows[0]);++fixture_generation;save_admin_language(NULL);assert(!admin.saving && fixture_profile_saves==2);
    close_admin();assert(!admin.language.screen);
    assert(!playback_calls && !live_calls && !blank_calls && !intensity_applies && !colour_calls);
    puts("Native language: authenticated cancel/save, French/Spanish persistence, accented glyphs, preserved user content, stable bindings, stale-credential refusal and zero output passed.");
}

static void test_global_accent(void)
{
    assert(interface_accent==PANEL_ORANGE);
    sign_in_display_fixture();
    lv_obj_update_layout(admin.surface);
    lv_area_t home_box,accent_box,save_box;
    lv_obj_get_coords(admin.home,&home_box);
    lv_obj_get_coords(admin.accent,&accent_box);lv_obj_get_coords(admin.save,&save_box);
    assert(home_box.x1==accent_box.x1 && home_box.x2==accent_box.x2);
    assert(lv_area_get_width(&accent_box)==448 && home_box.y2<accent_box.y1 && accent_box.y2<save_box.y1);
    lv_dropdown_set_selected(admin.accent,1);lv_event_send(admin.accent,LV_EVENT_VALUE_CHANGED,NULL);
    assert(!fixture_profile_saves && interface_accent==0x3564C8 && !lv_obj_has_state(admin.save,LV_STATE_DISABLED));
    save_native_frame("native-admin-accent-preview");
    tap_widget(admin.back);
    assert(admin.menu && admin.generation == fixture_generation && interface_accent == PANEL_ORANGE);
    save_native_frame("native-admin-options");
    static const char *const menu_order[] = {"PixLites", "Configure cues", "Network settings",
        "Display settings", "Sleep screen", "Language", "Factory reset"};
    assert(lv_obj_get_child_cnt(admin.menu) == sizeof(menu_order) / sizeof(menu_order[0]));
    for (size_t i = 0; i < sizeof(menu_order) / sizeof(menu_order[0]); ++i)
        label_is(lv_obj_get_child(lv_obj_get_child(admin.menu, i), 0), menu_order[i]);
    for(unsigned i=0;i<lv_obj_get_child_cnt(admin.menu);++i){
        lv_obj_t *row=lv_obj_get_child(admin.menu,i);lv_obj_update_layout(row);
        lv_area_t bounds;
        lv_obj_get_coords(row, &bounds);
        assert(lv_obj_get_width(row)==448 && lv_obj_get_height(row)==48 && bounds.x1==16 &&
            bounds.y1==88+54*i && bounds.y2<480);
    }
    tap_admin_section(ADMIN_MENU_DISPLAY);
    assert(lv_dropdown_get_selected(admin.accent)==0);
    lv_dropdown_set_selected(admin.accent,1);lv_event_send(admin.accent,LV_EVENT_VALUE_CHANGED,NULL);
    fixture_profile_save_result=ESP_ERR_NOT_SUPPORTED;
    tap_widget(admin.save);finish_admin_fixture();
    label_is(admin.message,"Update recovery firmware first.");
    assert(!admin.saving && !fixture_profile_saves && !fixture_accent && interface_accent==0x3564C8);
    assert(!lv_obj_has_state(admin.slider,LV_STATE_DISABLED) && !lv_obj_has_state(admin.home,LV_STATE_DISABLED) &&
        !lv_obj_has_state(admin.accent,LV_STATE_DISABLED));
    const int original_brightness=lv_slider_get_value(admin.slider);
    lv_slider_set_value(admin.slider,45,LV_ANIM_OFF);lv_event_send(admin.slider,LV_EVENT_VALUE_CHANGED,NULL);
    assert(backlight==45 && !pending_verification && !fixture_profile_saves);
    lv_dropdown_set_selected(admin.home,1);lv_event_send(admin.home,LV_EVENT_VALUE_CHANGED,NULL);
    assert(!lv_obj_has_state(admin.save,LV_STATE_DISABLED));
    lv_slider_set_value(admin.slider,original_brightness,LV_ANIM_OFF);
    lv_dropdown_set_selected(admin.home,admin.home_page);
    fixture_profile_save_result=ESP_OK;
    tap_widget(admin.save);assert(admin.saving && pending_verification);finish_admin_fixture();update_profile(NULL);
    assert(fixture_profile_saves==1 && interface_accent==0x3564C8 && fixture_accent==0x3564C9);
    assert(lv_obj_get_style_bg_color(admin.slider,LV_PART_INDICATOR).full==lv_color_hex(interface_accent).full);
    assert(lv_obj_has_state(admin.save,LV_STATE_DISABLED));
    lv_obj_clear_state(admin.save,LV_STATE_DISABLED);
    assert(lv_obj_get_style_bg_color(admin.save,0).full==lv_color_hex(interface_accent).full);
    assert(lv_obj_get_style_text_color(admin.save,0).full==lv_color_hex(0xFFFFFF).full);
    lv_obj_add_state(admin.save,LV_STATE_DISABLED);
    save_native_frame("native-accent-blue-admin");
    assert(!lv_obj_has_state(admin.slider,LV_STATE_DISABLED) && !lv_obj_has_state(admin.home,LV_STATE_DISABLED) &&
        !lv_obj_has_state(admin.accent,LV_STATE_DISABLED));
    lv_slider_set_value(admin.slider,45,LV_ANIM_OFF);lv_event_send(admin.slider,LV_EVENT_VALUE_CHANGED,NULL);
    lv_dropdown_set_selected(admin.home,1);lv_event_send(admin.home,LV_EVENT_VALUE_CHANGED,NULL);
    assert(backlight==45 && !pending_verification && fixture_profile_saves==1 && !lv_obj_has_state(admin.save,LV_STATE_DISABLED));
    close_admin();save_native_frame("native-accent-blue-cues");
    const profile_cue_visual_t fixed=cue_ui->profile.visuals[2];
    for(unsigned i=0;i<2;++i){fixture_accent=i%2?0x3564C9:1;++fixture_revision;update_profile(NULL);finish_motion();}
    lv_mem_monitor_t before, after;
    lv_mem_monitor(&before);
    uint32_t minimum_free[2] = {UINT32_MAX, UINT32_MAX};
    for (unsigned i = 0; i < 20; ++i) {
        fixture_accent = i % 2 ? 0x3564C9 : 1;
        ++fixture_revision;
        update_profile(NULL);
        finish_motion();
        lv_mem_monitor(&after);
        assert(after.used_cnt <= before.used_cnt);
        const unsigned batch = i / 10;
        if (after.free_size < minimum_free[batch]) minimum_free[batch] = after.free_size;
    }
    assert(minimum_free[1] >= minimum_free[0]);
    assert(!memcmp(&fixed,&cue_ui->profile.visuals[2],sizeof(fixed)));
    fixture_accent=0;++fixture_revision;update_profile(NULL);assert(interface_accent==PANEL_ORANGE);
    assert(!playback_calls && !live_calls && !blank_calls && !intensity_applies && !colour_calls);
    puts("Global native accent passed draft cancellation, one Save, shared blue controls/white ink, repeated updates, fixed cues, orange restoration and zero output.");
}

static void test_sleep_settings(void)
{
    sign_in_display_fixture();
    const unsigned saved_backlight = backlight;
    lv_slider_set_value(admin.slider, 45, LV_ANIM_OFF);
    lv_event_send(admin.slider, LV_EVENT_VALUE_CHANGED, NULL);
    assert(backlight == 45 && fixture_profile_saves == 0);
    assert_primary_style(admin.save, true);
    save_native_frame("native-primary-enabled");
    lv_obj_add_state(admin.save, LV_STATE_PRESSED);
    save_native_frame("native-primary-pressed");
    lv_obj_clear_state(admin.save, LV_STATE_PRESSED);
    tap_widget(admin.back);
    assert(admin.menu && admin.generation == fixture_generation && backlight == saved_backlight && !fixture_profile_saves);

    tap_admin_section(ADMIN_MENU_DISPLAY);
    save_native_frame("native-display-settings");
    assert_primary_style(admin.save, false);
    assert_header_bounds(admin.back);
    if (getenv("ADVATEK_TOUCH_ARTIFACT_DIR")) {
        lv_dropdown_open(admin.home);
        save_native_frame("native-home-dropdown");
        lv_dropdown_close(admin.home);
    }
    lv_area_t save, accent;
    lv_obj_get_coords(admin.save, &save);
    lv_obj_get_coords(admin.accent, &accent);
    assert(accent.x1 >= 0 && accent.y2 < save.y1 && save.x2 < 480);
    tap_widget(admin.back);
    tap_admin_section(ADMIN_MENU_SLEEP);
    lv_dropdown_set_selected(admin.sleep.idle, 2);
    lv_event_send(admin.sleep.idle, LV_EVENT_VALUE_CHANGED, NULL);
    tap_widget(admin.sleep.save);
    finish_admin_fixture();
    assert(fixture_idle_minutes == 5 && fixture_profile_saves == 1);

    for (unsigned i = 0; i < 20; ++i) {
        tap_admin_section(ADMIN_MENU_SLEEP);
        assert(admin.sleep.screen && !admin.menu && !pending_verification);
        lv_textarea_set_text(admin.sleep.title, "Cancelled wake message");
        lv_obj_clear_state(admin.sleep.enabled, LV_STATE_CHECKED);
        lv_event_send(admin.save, LV_EVENT_CLICKED, NULL);
        assert(!admin.saving && !pending_verification);
        tap_widget(admin.sleep.back);
        assert(admin.menu && admin.generation == fixture_generation);
        assert(fixture_wake && !strcmp(admin.wake_message, initial_panel_wake_title) && fixture_profile_saves == 1);
        assert(lv_mem_test() == LV_RES_OK);
    }

    tap_admin_section(ADMIN_MENU_SLEEP);
    assert(lv_obj_get_style_bg_color(admin.sleep.title, LV_PART_MAIN).full == lv_color_hex(PANEL_SURFACE).full);
    assert(lv_obj_get_style_bg_color(admin.sleep.keyboard, LV_PART_ITEMS).full == lv_color_hex(PANEL_SURFACE).full);
    tap_widget(admin.sleep.title);
    assert(!lv_obj_has_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(admin.sleep.save, LV_OBJ_FLAG_HIDDEN));
    lv_area_t note, keyboard, input;
    lv_obj_get_coords(admin.sleep.message, &note);
    lv_obj_get_coords(admin.sleep.keyboard, &keyboard);
    lv_obj_get_coords(admin.sleep.title, &input);
    assert(note.y2 < keyboard.y1 && input.y2 < note.y1 && keyboard.y2 < 480);
    lv_event_send(admin.sleep.keyboard, LV_EVENT_READY, NULL);
    assert(lv_obj_has_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN) && !lv_obj_has_flag(admin.sleep.save, LV_OBJ_FLAG_HIDDEN));
    const char *const invalid[] = {" ", " Leading space", "Trailing space "};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        lv_textarea_set_text(admin.sleep.title, invalid[i]);
        tap_widget(admin.sleep.save);
        assert(admin.sleep.screen && !pending_verification && fixture_profile_saves == 1);
    }
    lv_obj_clear_state(admin.sleep.enabled, LV_STATE_CHECKED);
    lv_textarea_set_text(admin.sleep.title, "1234567890123456789012345678901234567890");
    save_native_frame("native-sleep-screen");
    tap_widget(admin.sleep.save);
    assert(admin.saving && pending_verification == admin_store && fixture_profile_saves == 1);
    finish_admin_fixture();
    update_profile(NULL);
    assert(admin.menu && admin.generation == fixture_generation && fixture_profile_saves == 2);
    assert(!fixture_wake && fixture_idle_minutes == 5 && strlen(fixture_wake_message) == 40);
    label_is(wake_title, fixture_wake_message);
    tap_admin_section(ADMIN_MENU_SLEEP);
    assert(lv_obj_has_state(admin.sleep.idle, LV_STATE_DISABLED));
    lv_obj_add_state(admin.sleep.enabled, LV_STATE_CHECKED);
    lv_event_send(admin.sleep.enabled, LV_EVENT_VALUE_CHANGED, NULL);
    assert(!lv_obj_has_state(admin.sleep.idle, LV_STATE_DISABLED));
    lv_textarea_set_text(admin.sleep.title, "Touch to wake the venue controls");
    tap_widget(admin.sleep.save);
    finish_admin_fixture();
    update_profile(NULL);
    assert(admin.menu && fixture_wake && cue_ui->profile.wake_enabled && fixture_idle_minutes == 5 && fixture_profile_saves == 3);

    tap_admin_section(ADMIN_MENU_SLEEP);
    lv_textarea_set_text(admin.sleep.title, "Expired draft");
    lv_tick_inc(ADMIN_IDLE_MS);
    lv_event_send(admin.sleep.save, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.sleep.screen && !admin.menu && !admin.generation && fixture_profile_saves == 3);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_SLEEP);
    ++fixture_generation;
    lv_event_send(admin.sleep.save, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.sleep.screen && !admin.menu && !admin.generation && fixture_profile_saves == 3);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_SLEEP);
    lv_textarea_set_text(admin.sleep.title, "Stale draft");
    ++fixture_revision;
    lv_event_send(admin.sleep.save, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.sleep.screen && admin.menu && fixture_profile_saves == 3);
    label_is(admin.message, "Profile changed. Reopen Admin settings.");
    close_admin();
    update_profile(NULL);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_SLEEP);
    lv_textarea_set_text(admin.sleep.title, "Discard on sleep");
    enter_wake_screen();
    assert(!admin.sleep.screen && !admin.menu && !admin.generation && fixture_profile_saves == 3);
    finish_motion();
    touch(240,240,true); touch(240,240,false);
    finish_motion();
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_SLEEP);
    lv_textarea_set_text(admin.sleep.title, "Discard on lock");
    fixture_operator.enabled = operator_policy.enabled = true;
    lock_operator(NULL);
    assert(operator_locked && !admin.sleep.screen && !admin.menu && !admin.generation && fixture_profile_saves == 3);
    assert(!strcmp(fixture_wake_message, "Touch to wake the venue controls"));
    assert(!pending_verification && !playback_calls && !live_calls && !blank_calls && !colour_calls && !intensity_applies && !intensity_releases);
    puts("Native sleep settings passed menu returns, draft cancellation, bounded title, one-save persistence, expiry, revocation and profile change.");
}

static void tap_fixture_object(lv_obj_t *object)
{
    lv_obj_update_layout(lv_scr_act());
    lv_area_t bounds;
    lv_obj_get_coords(object, &bounds);
    const int x = (bounds.x1 + bounds.x2) / 2, y = (bounds.y1 + bounds.y2) / 2;
    touch(x, y, true);
    touch(x, y, false);
}

static void test_group_cues(void)
{
    fixture_group_run = fixture_playback_enabled = fixture_link = true;
    fixture_colour_channels = 3;
    cue_ui->profile.controller_count = 16;
    cue_ui->profile.group_count = 1;
    strcpy(cue_ui->profile.groups[0].id,"lobby"); strcpy(cue_ui->profile.groups[0].name,"Lobby");
    cue_ui->profile.groups[0].members=0xffff;
    cue_ui->profile.cue_groups[0]=1;
    cue_ui->profile.playback[0].mode=PROFILE_CUE_FILE_LOOP;
    for (unsigned member=0; member<16; ++member) {
        snprintf(cue_ui->profile.controllers[member].mac,13,"02ABCDEF%04u",member+1);
        snprintf(cue_ui->profile.controllers[member].ip,16,"192.0.2.%u",44+member);
        strcpy(cue_ui->profile.controllers[member].model,"PixLite Mk3");
        snprintf(cue_ui->profile.group_files[0][member],64,"Member %u.scn",member+1);
        group_results[member]=member == 0 ? PIXLITE_PLAY_UNKNOWN : PIXLITE_PLAY_VERIFIED;
    }
    strcpy(cue_ui->profile.playback[0].file,cue_ui->profile.group_files[0][0]);
    strcpy(cue_ui->profile.playback[0].mac,cue_ui->profile.controllers[0].mac);
    const profile_cue_visual_t visual = cue_ui->profile.visuals[0];
    assert(edit_saved_cue(&cue_ui->profile,0,0,1,true,"Moved group",NULL,&visual,&cue_ui->profile.colours[0]));
    assert(cue_ui->profile.cue_groups[1] == 1 && !strcmp(cue_ui->profile.group_files[1][15],"Member 16.scn"));
    assert(edit_saved_cue(&cue_ui->profile,0,1,0,true,"Lobby",NULL,&visual,&cue_ui->profile.colours[1]));
    assert(cue_ui->profile.cue_groups[0] == 1 && !cue_ui->profile.cue_groups[1]);
    for (unsigned cycle=0; cycle<2; ++cycle) {
        offer_file_playback("Lobby",&cue_ui->profile.playback[0]);
        assert(cue_playback.pending && cue_ui->group.count == 16 && !group_requests);
        tap_fixture_object(cue_playback.confirm); assert(!pending_verification);
        for (unsigned member=1; member<16; ++member) tap_fixture_object(cue_playback.review);
        assert(cue_ui->group.review == 15);
        if (!cycle) {cancel_cue_confirmation(); assert(!group_requests && !cue_playback.review); continue;}
        tap_fixture_object(cue_playback.confirm);
        assert(pending_verification == play_cue_worker); pending_verification=NULL; play_cue_worker(NULL); poll_cue_playback(NULL);
    }
    assert(group_requests == 16 && last_action.group_count == 16 && last_action.members[0].result == PIXLITE_PLAY_UNKNOWN);
    assert(last_action.members[15].result == PIXLITE_PLAY_VERIFIED);
    for (unsigned member=0; member<16; ++member) assert(!strcmp(group_files_sent[member],cue_ui->profile.group_files[0][member]));
    show_last_action(NULL); assert(more.result_next);
    for (unsigned member=1; member<16; ++member) next_group_result(NULL);
    assert(more.result_page == 15 && strstr(lv_label_get_text(more.result_detail),"Member 16 of 16"));
    sleep_clicked(NULL); assert(!more.result_next);
    lv_obj_add_flag(wake_screen,LV_OBJ_FLAG_HIDDEN);
    waking=false;
    close_last_action(NULL);
    /* Incomplete and confirmed missing mappings cannot dispatch or be cleared by another member. */
    memset(cue_ui->profile.group_files[0][1],0,64);
    offer_file_playback("Incomplete",&cue_ui->profile.playback[0]); assert(!cue_playback.pending);
    strcpy(cue_ui->profile.group_files[0][1],"Member 2.scn");
    pixlite_native_catalogue_t catalogue={.state=PIXLITE_CATALOGUE_COMPLETE,.count=1};
    strcpy(catalogue.files[0],cue_ui->profile.group_files[0][0]);
    reconcile_cue_media(&cue_ui->profile.controllers[1],&catalogue,fixture_generation);
    assert(!cue_ui->media_missing[0] && cue_ui->group_missing[0] == 2);
    reconcile_cue_media(&cue_ui->profile.controllers[0],&catalogue,fixture_generation);
    assert(!cue_ui->media_missing[0] && cue_ui->group_missing[0] == 2);
    offer_file_playback("Partial",&cue_ui->profile.playback[0]);
    assert(cue_playback.pending && cue_ui->group.blocked == 2);
    // A confirmed deletion affects only this controller. Its missing row
    // must keep its original position between the two dispatched members.
    group_requests=0;
    skip_second_member=true;
    memset(group_files_sent,0,sizeof(group_files_sent));
    for (unsigned member=1; member<16; ++member) tap_fixture_object(cue_playback.review);
    tap_fixture_object(cue_playback.confirm);
    assert(pending_verification == play_cue_worker);
    pending_verification=NULL; play_cue_worker(NULL); poll_cue_playback(NULL);
    skip_second_member=false;
    assert(group_requests==15 && !group_files_sent[1][0] && !strcmp(group_files_sent[2],"Member 3.scn"));
    assert(last_action.members[0].result==PIXLITE_PLAY_UNKNOWN && last_action.members[2].result==PIXLITE_PLAY_VERIFIED);
    assert(last_action.members[1].result==PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE);
    more.result_page=1;
    show_last_action(NULL);
    const char *text=lv_label_get_text(more.result_detail);
    assert(strstr(text,"Media missing") && strstr(text,"Loop until stopped") && strstr(text,"Member 2") && !strstr(text,".scn"));
    close_last_action(NULL);
    strcpy(catalogue.files[0],cue_ui->profile.group_files[0][1]);
    reconcile_cue_media(&cue_ui->profile.controllers[1],&catalogue,fixture_generation);
    assert(!cue_ui->media_missing[0]);
    /* One member loses authority: no retry and all remaining members stay blocked. */
    group_requests=0; group_expire_after=1;
    offer_file_playback("Expire",&cue_ui->profile.playback[0]);
    for (unsigned member=1; member<16; ++member) tap_fixture_object(cue_playback.review);
    tap_fixture_object(cue_playback.confirm); pending_verification=NULL; play_cue_worker(NULL); poll_cue_playback(NULL);
    assert(group_requests == 1 && last_action.members[0].result == PIXLITE_PLAY_UNKNOWN &&
        last_action.members[1].result == PIXLITE_PLAY_BLOCKED);
    group_requests=group_expire_after=0;
    cue_ui->profile.groups[0].members=3;
    cue_ui->profile.playback[0].mode=PROFILE_CUE_COLOUR;
    memset(cue_ui->profile.playback[0].file,0,64);
    cue_ui->profile.colours[0]=(profile_cue_colour_t){.pixel_type="WS2811",.channels=3,.values={128,64,32}};
    fixture_group_bad_layout=true;
    offer_file_playback("Colour",&cue_ui->profile.playback[0]); tap_fixture_object(cue_playback.review); tap_fixture_object(cue_playback.confirm);
    pending_verification=NULL; play_cue_worker(NULL); poll_cue_playback(NULL);
    assert(!group_requests); /* All layouts checked before the first write. */
    fixture_group_bad_layout=false;
    offer_file_playback("Colour",&cue_ui->profile.playback[0]); tap_fixture_object(cue_playback.review); tap_fixture_object(cue_playback.confirm);
    pending_verification=NULL; play_cue_worker(NULL); poll_cue_playback(NULL);
    assert(group_requests == 2);
    cue_ui->profile.white_orders[1]=PROFILE_WHITE_COOL_WARM;
    for (unsigned channels=4;channels<=5;++channels) {
        group_requests=0;fixture_group_mixed=channels;
        cue_ui->profile.colours[0]=(profile_cue_colour_t){.pixel_type="Covering head",.channels=channels,.values={128,64,32,40,channels==5?180:0}};
        offer_file_playback("Mixed Colour",&cue_ui->profile.playback[0]);
        tap_fixture_object(cue_playback.review);tap_fixture_object(cue_playback.confirm);
        pending_verification=NULL;play_cue_worker(NULL);poll_cue_playback(NULL);
        assert(group_requests==2 && cue_ui->group.colours[0].layout.channels==3 && cue_ui->group.colours[1].layout.channels==channels);
        assert(!cue_ui->group.colours[0].values[3] && !cue_ui->group.colours[0].values[4]);
        assert(cue_ui->group.colours[1].values[3]==40 && cue_ui->group.colours[1].values[4]==(channels==5?180:0));
    }
    group_requests=0;fixture_group_mixed=5;
    cue_ui->profile.colours[0].white_mode=PROFILE_COLOUR_WARM_COOL;
    cue_ui->profile.white_orders[1]=PROFILE_WHITE_COOL_WARM;
    offer_file_playback("Mixed semantic Colour",&cue_ui->profile.playback[0]);
    tap_fixture_object(cue_playback.review);tap_fixture_object(cue_playback.confirm);
    pending_verification=NULL;play_cue_worker(NULL);poll_cue_playback(NULL);
    assert(group_requests==2 && cue_ui->group.colours[1].values[3]==180 && cue_ui->group.colours[1].values[4]==40);
    group_requests=0;cue_ui->profile.white_orders[1]=PROFILE_WHITE_UNASSIGNED;
    offer_file_playback("Unknown white roles",&cue_ui->profile.playback[0]);
    tap_fixture_object(cue_playback.review);tap_fixture_object(cue_playback.confirm);
    pending_verification=NULL;play_cue_worker(NULL);poll_cue_playback(NULL);
    assert(!group_requests);
    fixture_group_mixed=false;
    puts("Native groups passed 16 distinct files, reviewed confirmation, cancel, partial/unknown results, expiry without retry, per-member deletion and all-layout Colour preflight.");
}

static void test_light_switch(void)
{
    finish_motion();
    assert(cue_ui->index == cue_ui->profile.home_page && cue_ui->index != 0);
    label_is(cue_ui->name, "Lights");
    assert(!pending_verification && !playback_calls && !blank_calls && !live_calls);
    label_is(cue_ui->lights_status, "Playback details unavailable");

    fixture_auto_reads = true;
    fixture_link = false;
    poll_controllers();
    lv_tick_inc(15000);
    poll_controllers();
    label_is(cue_ui->lights_status, "Controller offline");
    assert(!pending_verification);

    fixture_link = true;
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Controller offline");
    lv_tick_inc(2000);
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Playback details unavailable");

    fixture_read_operation = "File";
    fixture_read_file = "Rainbow.scn";
    lv_tick_inc(5000);
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Playing: Rainbow");

    fixture_read_file = "Evening.pl";
    lv_tick_inc(5000);
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Playing: Evening");
    lv_area_t status_area;
    lv_obj_get_coords(cue_ui->lights_status, &status_area);
    assert(status_area.y1 >= 320 && status_area.y2 < 359);
    save_native_frame("native-lights-playback");

    fixture_auto_reads = false;
    lv_tick_inc(10000);
    poll_controllers();
    label_is(cue_ui->lights_status, "Playback status stale");
    assert(!pending_verification);
    save_native_frame("native-lights-stale");

    fixture_auto_reads = true;
    fixture_link = false;
    poll_controllers();
    lv_tick_inc(15000);
    poll_controllers();
    label_is(cue_ui->lights_status, "Controller offline");
    save_native_frame("native-lights-offline");
    fixture_read_mode = "live";
    fixture_read_file = fixture_read_operation = NULL;
    fixture_link = true;
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Controller offline");
    lv_tick_inc(2000);
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Live");

    fixture_read_mode = "playback";
    fixture_read_operation = "Blank";
    lv_tick_inc(5000);
    poll_controllers();
    finish_observer_fixture();
    label_is(cue_ui->lights_status, "Blank");
    fixture_auto_reads = false;
    cue_ui->index = 0;
    render_cue_page();
    assert(lv_obj_has_flag(cue_ui->lights_status, LV_OBJ_FLAG_HIDDEN));
    cue_ui->index = cue_ui->profile.home_page;
    render_cue_page();
    lv_obj_update_layout(cue_ui->grid);
    label_is(cue_ui->lights_status, "Blank");
    assert(!pending_verification && !playback_calls && !blank_calls && !live_calls);

    lv_area_t on, off;
    lv_obj_get_coords(cue_ui->buttons[0], &on);
    lv_obj_get_coords(cue_ui->buttons[1], &off);
    assert(lv_area_get_width(&on) == 400 && lv_area_get_height(&on) == 100);
    assert(on.x1 == off.x1 && on.x2 == off.x2 && on.y2 + 11 == off.y1 && off.y2 < 420);
    const profile_controller_t *controller = &cue_ui->profile.controllers[0];
    pixlite_native_catalogue_t catalogue = {.state = PIXLITE_CATALOGUE_COMPLETE};
    catalogue.state = PIXLITE_CATALOGUE_NO_CARD;
    reconcile_cue_media(controller, &catalogue, fixture_generation);
    assert(cue_ui->buttons[0] && lv_obj_has_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN));
    catalogue.state = PIXLITE_CATALOGUE_COMPLETE;
    catalogue.hidden_count = 1;
    strcpy(catalogue.files[PIXLITE_MAX_MEDIA - 1], "Evening.pl");
    reconcile_cue_media(controller, &catalogue, fixture_generation);
    label_is(cue_ui->lights_missing, "Saved media unavailable");
    catalogue.hidden_count = 0;
    reconcile_cue_media(controller, &catalogue, fixture_generation);
    update_lights_status();
    assert(!cue_ui->buttons[0] && cue_ui->buttons[1]);
    label_is(cue_ui->lights_missing, "Playlist missing");
    assert(!lv_obj_has_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN));
    finish_motion();
    lv_area_t remaining;
    lv_obj_get_coords(cue_ui->buttons[1], &remaining);
    assert(remaining.x1 == off.x1 && remaining.y1 == off.y1);
    touch(on.x1 + 30, on.y1 + 30, true);
    touch(on.x1 + 30, on.y1 + 30, false);
    assert(!cue_playback.pending && !pending_verification && !blank_calls);
    catalogue.count = 1;
    strcpy(catalogue.files[0], "Evening.pl");
    reconcile_cue_media(controller, &catalogue, fixture_generation);
    assert(cue_ui->buttons[0] && cue_ui->buttons[1]);

    for (unsigned cue = 0; cue < 2; ++cue) {
        tap_fixture_object(cue_ui->buttons[cue]);
        assert(cue_playback.pending && !pending_verification);
        assert(cue_playback.action == (cue ? PIXLITE_ACTION_BLANK : PIXLITE_ACTION_FILE));
        assert(playback_calls == cue && !blank_calls && !live_calls);
        tap_fixture_object(cue_playback.confirm);
        assert(pending_verification == play_cue_worker && !cue_playback.pending);
        pending_verification = NULL;
        play_cue_worker(NULL);
        poll_cue_playback(NULL);
        assert(playback_calls == 1 && blank_calls == cue && !live_calls);
    }
    assert(lv_obj_has_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN));
    fixture_playback_result = PIXLITE_PLAY_PLAYLIST_SCENE_MISSING;
    tap_fixture_object(cue_ui->buttons[0]);
    assert(cue_playback.pending && !pending_verification);
    tap_fixture_object(cue_playback.confirm);
    assert(pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    label_is(cue_ui->status, "Scene missing from playlist");
    assert(playback_calls == 2 && blank_calls == 1 && !live_calls && !fixture_profile_saves);
    puts("Lights passed silent boot, scene and playlist readback, expiry, offline and recovery, missing media and separate action feedback.");
}

static void test_saved_mode_cues(void)
{
    fixture_playback_enabled = fixture_link = true;
    fixture_playback_result = PIXLITE_PLAY_VERIFIED;
    cue_ui->index = 0;
    render_cue_page();
    finish_motion();
    pixlite_native_catalogue_t empty_catalogue = {.state = PIXLITE_CATALOGUE_COMPLETE};
    reconcile_cue_media(&cue_ui->profile.controllers[0], &empty_catalogue, fixture_generation);
    assert(!cue_ui->media_missing[0] && !cue_ui->media_missing[1]);
    for (unsigned cue = 0; cue < 2; ++cue) {
        tap_fixture_object(cue_ui->buttons[cue]);
        assert(cue_playback.pending && !pending_verification);
        assert(cue_playback.action == (cue ? PIXLITE_ACTION_BLANK : PIXLITE_ACTION_LIVE));
        assert(strstr(lv_label_get_text(cue_playback.detail), cue ? "Blank output" : "live input"));
        assert(live_calls == (cue ? 1 : 0) && !blank_calls && !playback_calls);
        tap_fixture_object(cue_playback.confirm);
        assert(pending_verification == play_cue_worker && !cue_playback.pending);
        pending_verification = NULL;
        play_cue_worker(NULL);
        poll_cue_playback(NULL);
        assert(live_calls == 1 && blank_calls == cue && !playback_calls);
    }
    assert(!catalogue_reads && !fixture_profile_saves && !intensity_applies && !intensity_releases);
    offer_file_playback("Saved Live", &cue_ui->profile.playback[0]);
    assert(cue_playback.pending);
    cancel_cue_confirmation();
    assert(!pending_verification && live_calls == 1 && blank_calls == 1);
    offer_file_playback("Saved Blank", &cue_ui->profile.playback[1]);
    lv_tick_inc((CUE_CONFIRM_US / 1000) + 1);
    poll_cue_playback(NULL);
    assert(!cue_playback.pending && !pending_verification);
    offer_file_playback("Saved Blank", &cue_ui->profile.playback[1]);
    ++fixture_revision;
    tap_fixture_object(cue_playback.confirm);
    assert(!cue_playback.pending && !pending_verification);
    update_profile(NULL);
    offer_file_playback("Saved Live", &cue_ui->profile.playback[0]);
    ++fixture_generation;
    tap_fixture_object(cue_playback.confirm);
    assert(!cue_playback.pending && !pending_verification);
    assert(live_calls == 1 && blank_calls == 1 && !playback_calls && !catalogue_reads);
    puts("Saved Live and Blank cues passed host pointer confirmation, distinct captured actions, catalogue independence, expiry and stale-state refusal with fake transport.");
}

static void test_edit_mode_cues(void)
{
    fixture_cue_profile.controller_count = PROFILE_MAX_CONTROLLERS;
    for (unsigned i = 1; i < PROFILE_MAX_CONTROLLERS; ++i) {
        profile_controller_t *controller = &fixture_cue_profile.controllers[i];
        snprintf(controller->mac, sizeof(controller->mac), "02ABCDEF%04u", i + 1);
        snprintf(controller->ip, sizeof(controller->ip), "192.0.2.%u", i + 44);
        strcpy(controller->model, "PixLite Mk3");
    }
    ++fixture_revision;
    update_profile(NULL);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    assert(admin.cue_screen && !pending_verification);
    const profile_cue_playback_t untouched = *panel_profile_cue_playback(&fixture_cue_profile, 1, 0);
    for (unsigned kind = 1; kind <= 2; ++kind) {
        lv_dropdown_set_selected(admin.cue, kind - 1);
        lv_event_send(admin.cue, LV_EVENT_VALUE_CHANGED, NULL);
        open_cue_binding(NULL);
        assert(admin.action_picker.screen && !admin.cue_screen && !pending_verification);
        lv_dropdown_set_selected(admin.action_picker.kind, kind);
        lv_event_send(admin.action_picker.kind, LV_EVENT_VALUE_CHANGED, NULL);
        lv_dropdown_set_selected(admin.action_picker.controller, kind == 1 ? 15 : 0);
        if (kind == 1) {
            save_native_frame("native-cue-action");
            assert_footer_pair(lv_obj_get_child(admin.action_picker.screen, lv_obj_get_child_cnt(admin.action_picker.screen) - 2), admin.action_picker.next);
        }
        lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!admin.action_picker.screen && admin.cue_screen && !pending_verification);
        assert(admin.binding_draft.mode == (kind == 1 ? PROFILE_CUE_LIVE : PROFILE_CUE_BLANK));
        assert(!admin.binding_draft.file[0] && !lv_obj_has_state(admin.cue_save, LV_STATE_DISABLED));
        assert(fixture_profile_saves == kind - 1);
        lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        const profile_cue_playback_t *binding = panel_profile_cue_playback(&fixture_cue_profile, 0, kind - 1);
        assert(binding && binding->mode == (kind == 1 ? PROFILE_CUE_LIVE : PROFILE_CUE_BLANK));
        assert(!strcmp(binding->mac, fixture_cue_profile.controllers[kind == 1 ? 15 : 0].mac));
        assert(fixture_profile_saves == kind);
    }
    assert(!memcmp(&untouched, panel_profile_cue_playback(&fixture_cue_profile, 1, 0), sizeof(untouched)));
    const profile_cue_playback_t original_draft = admin.binding_draft;
    finish_motion();
    lv_mem_monitor_t before, after;
    lv_mem_monitor(&before);
    /* Free bytes can oscillate as blocks are reused. Compare equal batches,
       while rejecting growth in live allocations on every cycle. */
    uint32_t minimum_free[2] = {UINT32_MAX, UINT32_MAX};
    for (unsigned i = 0; i < 20; ++i) {
        open_cue_binding(NULL);
        lv_dropdown_set_selected(admin.action_picker.kind, 0);
        lv_event_send(lv_obj_get_child(admin.action_picker.screen, -2), LV_EVENT_SHORT_CLICKED, NULL);
        finish_motion();
        assert(!memcmp(&admin.binding_draft, &original_draft, sizeof(original_draft)));
        lv_mem_monitor(&after);
        assert(after.used_cnt <= before.used_cnt);
        const unsigned batch = i / 10;
        if (after.free_size < minimum_free[batch]) minimum_free[batch] = after.free_size;
    }
    lv_mem_monitor(&after);
    printf("Mode editor minimum free heap by ten-cycle batch: %u, %u.\n", (unsigned)minimum_free[0], (unsigned)minimum_free[1]);
    assert(minimum_free[1] >= minimum_free[0] && fixture_profile_saves == 2);
    lv_dropdown_set_selected(admin.cue_page, 1);
    lv_event_send(admin.cue_page, LV_EVENT_VALUE_CHANGED, NULL);
    const unsigned count = fixture_cue_profile.pages[1].cue_count;
    lv_dropdown_set_selected(admin.cue, count);
    lv_event_send(admin.cue, LV_EVENT_VALUE_CHANGED, NULL);
    open_cue_binding(NULL);
    lv_dropdown_set_selected(admin.action_picker.kind, 1);
    lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
    lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
    finish_admin_fixture();
    assert(fixture_profile_saves == 3 && fixture_cue_profile.pages[1].cue_count == count + 1);
    char created[PROFILE_CUE_ID_BYTES];
    strcpy(created, fixture_cue_profile.pages[1].cues[count].id);
    lv_dropdown_set_selected(admin.position, 0);
    lv_event_send(admin.position, LV_EVENT_VALUE_CHANGED, NULL);
    lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
    finish_admin_fixture();
    assert(fixture_profile_saves == 4 && !strcmp(fixture_cue_profile.pages[1].cues[0].id, created));
    assert(panel_profile_cue_playback(&fixture_cue_profile, 1, 0)->mode == PROFILE_CUE_LIVE);
    assert(panel_profile_cue_playback(&fixture_cue_profile, 1, 1)->mode == untouched.mode);
    open_cue_binding(NULL);
    lv_tick_inc(ADMIN_IDLE_MS);
    lv_event_send(admin.action_picker.kind, LV_EVENT_VALUE_CHANGED, NULL);
    admin_poll(NULL);
    assert(!admin.action_picker.screen && !admin.generation && fixture_profile_saves == 4);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    open_cue_style(NULL);
    lv_tick_inc(ADMIN_IDLE_MS);
    lv_event_send(admin.style.icon, LV_EVENT_VALUE_CHANGED, NULL);
    admin_poll(NULL);
    assert(!admin.style.screen && !admin.generation && fixture_profile_saves == 4);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    open_cue_binding(NULL);
    ++fixture_revision;
    lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.action_picker.screen && fixture_profile_saves == 4);
    assert(!catalogue_reads && !pending_verification && !playback_calls && !live_calls && !blank_calls);
    puts("Native cue action editing passed Live/Blank saves, sixteen targets, add/reorder preservation, cancel, expiry, stale revision and stable heap without output or catalogue reads.");
}

static void enter_operator_fixture(void)
{
    touch(130,185,true); touch(130,185,false);
    touch(240,185,true); touch(240,185,false);
    touch(350,185,true); touch(350,185,false);
    touch(130,250,true); touch(130,250,false);
    touch(350,370,true); touch(350,370,false);
    assert(pending_verification == verify_operator);
}

static void choose_colour_fixture(void)
{
    const unsigned calls = colour_calls;
    open_cue_binding(NULL);
    assert(admin.action_picker.screen);
    lv_dropdown_set_selected(admin.action_picker.kind, 3);
    lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
    assert(admin.colour_staging && panel_colour_ui_is_open() && !admin.cue_screen);
    assert(colour_ui.ops.selection_only && colour_ui.apply);
    const bool loading_saved = colour_ui.initial_pending;
    const profile_cue_colour_t original = colour_ui.initial;
    if (loading_saved) {
        const unsigned level = panel_rgb_level(colour_ui.rgb_level);
        lv_slider_set_value(colour_ui.level,0,LV_ANIM_OFF);lv_event_send(colour_ui.level,LV_EVENT_VALUE_CHANGED,NULL);
        assert(colour_ui.initial_pending);
        for(unsigned i=0;i<5;++i)assert(colour_ui.values[i]==original.values[i]);
        lv_slider_set_value(colour_ui.level,level,LV_ANIM_OFF);lv_event_send(colour_ui.level,LV_EVENT_VALUE_CHANGED,NULL);
    }

    finish_colour_fixture();
    assert(colour_ui.valid && !playback_calls && !live_calls && !blank_calls && colour_calls == calls);
    if(loading_saved && colour_ui.layout.channels==original.channels && !strcmp(colour_ui.layout.pixel_type,original.pixel_type))
        for(unsigned i=0;i<5;++i)assert(colour_ui.values[i]==original.values[i]);

}

static void test_osc_priority(void)
{
    connected_ethernet_fixture();
    fixture_playback_enabled = true;
    cue_ui->profile.controller_count = 1;
    cue_ui->profile.controllers[0] = (profile_controller_t){
        .mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "PixLite Mk3",
    };
    cue_ui->profile.colour_page_enabled = true;
    cue_ui->profile.playback_count = 2;
    cue_ui->profile.playback[0] = (profile_cue_playback_t){.slot = 0, .mac = "02ABCDEF0001", .mode = PROFILE_CUE_BLANK};
    cue_ui->profile.playback[1] = (profile_cue_playback_t){.slot = PROFILE_MAX_CUES, .mac = "02ABCDEF0001", .mode = PROFILE_CUE_LIVE};
    show_setup(false);
    cue_ui->index = 0;
    render_cue_page();
    open_colour(NULL);
    finish_colour_fixture();
    change_colour_slider(colour_ui.level, 30000);
    assert(pending_verification == output_worker);

    fixture_osc_id = cue_ui->profile.pages[1].cues[0].id;
    poll_osc(NULL);
    assert(osc_waiting && !panel_colour_ui_is_open() && cue_ui->index == 1);
    assert(pending_verification == output_worker && !live_calls);
    finish_colour_output();
    assert(!colour_calls);
    poll_osc(NULL);
    assert(!osc_waiting && cue_playback.running && pending_verification == play_cue_worker);

    fixture_osc_id = cue_ui->profile.pages[0].cues[0].id;
    poll_osc(NULL);
    assert(cue_ui->index == 0 && osc_waiting && pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(live_calls == 1 && !blank_calls);
    poll_osc(NULL);
    assert(!osc_waiting && pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(blank_calls == 1 && live_calls == 1 && !colour_calls);

    // A locked screen must neither expose the destination page nor disable OSC.
    operator_locked = true;
    lv_obj_clear_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN);
    fixture_osc_id = cue_ui->profile.pages[1].cues[0].id;
    poll_osc(NULL);
    assert(operator_locked && visible(operator_lock.surface) && cue_ui->index == 0);
    assert(!cue_playback.pending && pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(live_calls == 2 && blank_calls == 1 && operator_locked);
    operator_locked = false;
    lv_obj_add_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN);
    const profile_cue_playback_t *tile = &cue_ui->profile.playback[0];
    run_touch_binding("Review", tile);
    assert(cue_playback.pending && !pending_verification);
    cancel_cue_confirmation();
    cue_ui->profile.visuals[tile->slot].immediate_touch = 1;
    run_touch_binding("Immediate", tile);
    assert(!cue_playback.pending && pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(blank_calls == 2 && live_calls == 2);
}

static void test_edit_colour_cues(void)
{
    connected_ethernet_fixture();
    fixture_playback_enabled = fixture_link = true;
    fixture_cue_profile.colour_page_enabled = false;
    fixture_cue_profile.controller_count = PROFILE_MAX_CONTROLLERS;
    for (unsigned i = 1; i < PROFILE_MAX_CONTROLLERS; ++i) {
        snprintf(fixture_cue_profile.controllers[i].mac, sizeof(fixture_cue_profile.controllers[i].mac), "02ABCDEF%04u", i + 1);
        snprintf(fixture_cue_profile.controllers[i].ip, sizeof(fixture_cue_profile.controllers[i].ip), "192.0.2.%u", i + 44);
        memset(fixture_cue_profile.controllers[i].model, 'M', sizeof(fixture_cue_profile.controllers[i].model) - 1);
    }
    fixture_cue_profile.white_orders[0] = PROFILE_WHITE_COOL_WARM;
    ++fixture_revision;
    update_profile(NULL);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    const profile_cue_playback_t neighbour = *panel_profile_cue_playback(&fixture_cue_profile, 0, 1);
    choose_colour_fixture();
    for (unsigned i = 0; i < 5; ++i) {
        lv_slider_set_value(colour_ui.sliders[i], 21 + i * 10, LV_ANIM_OFF);
        lv_event_send(colour_ui.sliders[i], LV_EVENT_VALUE_CHANGED, NULL);
    }
    assert(admin.colour_staging && !cue_playback.pending && !fixture_profile_saves);
    lv_mem_monitor_t rendering;
    lv_mem_monitor(&rendering);
    printf("Colour editor before frame: %u free, %u largest.\n", (unsigned)rendering.free_size, (unsigned)rendering.free_biggest_size);
    fine_changed(NULL);lv_event_send(colour_ui.numbers[4],LV_EVENT_SHORT_CLICKED,NULL);
    assert(colour_ui.value_editor);finish_motion();save_native_frame("native-full-roster-colour-keypad");lv_mem_monitor(&rendering);
    printf("Full-roster Colour value keypad: %u free, %u largest.\n",(unsigned)rendering.free_size,(unsigned)rendering.free_biggest_size);
    lv_event_send(lv_obj_get_child(colour_ui.value_editor,-1),LV_EVENT_CANCEL,NULL);assert(!colour_ui.value_editor);fine_changed(NULL);

    finish_motion();
    lv_obj_t *wheel_image = lv_obj_get_child(colour_ui.wheel, 0);
    lv_area_t wheel_bounds;
    lv_obj_get_coords(wheel_image, &wheel_bounds);
    assert(!colour_ui.wheel_image.header.always_zero && !colour_ui.wheel_image.header.reserved &&
        lv_img_src_get_type(&colour_ui.wheel_image) == LV_IMG_SRC_VARIABLE);
    assert(lv_area_get_width(&wheel_bounds) == WHEEL_SIZE && lv_area_get_height(&wheel_bounds) == WHEEL_SIZE);
    assert(frame[(wheel_bounds.y1 + 10) * 480 + wheel_bounds.x1 + WHEEL_SIZE / 2].full ==
        lv_img_buf_get_px_color(&colour_ui.wheel_image, WHEEL_SIZE / 2, 10, lv_color_black()).full);
    save_native_frame("native-cue-colour");
    lv_event_send(colour_ui.apply, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!admin.colour_staging && !panel_colour_ui_is_open() && admin.cue_screen && !fixture_profile_saves);
    assert(admin.binding_draft.mode == PROFILE_CUE_COLOUR && !admin.binding_draft.file[0]);
    assert(admin.colour_draft.channels == 5 && admin.colour_draft.white_mode == PROFILE_COLOUR_WARM_COOL);
    for (unsigned i = 0; i < 5; ++i) assert(admin.colour_draft.values[i] == 21 + i * 10);
    assert(!lv_obj_has_state(admin.cue_save, LV_STATE_DISABLED));
    lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
    finish_admin_fixture();
    assert(fixture_profile_saves == 1 && fixture_cue_profile.playback[0].mode == PROFILE_CUE_COLOUR);
    assert(!memcmp(&neighbour, panel_profile_cue_playback(&fixture_cue_profile, 0, 1), sizeof(neighbour)));
    const profile_cue_colour_t saved = fixture_cue_profile.colours[0];
    finish_motion();
    lv_mem_monitor_t before, after;
    lv_mem_monitor(&before);
    uint32_t minimum_free[2] = {UINT32_MAX, UINT32_MAX};
    for (unsigned repeat = 0; repeat < 12; ++repeat) {
        choose_colour_fixture();
        for (unsigned i = 0; i < 5; ++i) assert(colour_ui.values[i] == saved.values[i]);
        lv_slider_set_value(colour_ui.sliders[3], 230, LV_ANIM_OFF);
        lv_event_send(colour_ui.sliders[3], LV_EVENT_VALUE_CHANGED, NULL);
        lv_event_send(lv_obj_get_child(colour_ui.surface, 2), LV_EVENT_SHORT_CLICKED, NULL);
        assert(admin.cue_screen && !admin.colour_staging && !memcmp(&admin.colour_draft, &saved, sizeof(saved)));
        finish_motion();
        lv_mem_monitor(&after);
        assert(after.used_cnt <= before.used_cnt);
        const unsigned batch = repeat / 6;
        if (after.free_size < minimum_free[batch]) minimum_free[batch] = after.free_size;
    }
    lv_mem_monitor(&after);
    printf("Colour editor minimum free heap by six-cycle batch: %u, %u.\n", (unsigned)minimum_free[0], (unsigned)minimum_free[1]);
    assert(minimum_free[1] >= minimum_free[0] && fixture_profile_saves == 1);
    lv_dropdown_set_selected(admin.position, 1);
    lv_event_send(admin.position, LV_EVENT_VALUE_CHANGED, NULL);
    lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
    finish_admin_fixture();
    assert(fixture_profile_saves == 2 && !memcmp(&fixture_cue_profile.colours[1], &saved, sizeof(saved)));
    assert(!fixture_cue_profile.colours[0].channels && panel_profile_cue_playback(&fixture_cue_profile, 0, 1)->mode == PROFILE_CUE_COLOUR);
    close_admin();
    update_profile(NULL);
    const profile_cue_playback_t *binding = panel_profile_cue_playback(&cue_ui->profile, 0, 1);
    offer_file_playback("Saved colour", binding);
    assert(cue_playback.pending && !pending_verification && !colour_calls);
    assert(cue_playback.colour.values[3] == saved.values[4] && cue_playback.colour.values[4] == saved.values[3]);
    tap_fixture_object(cue_playback.confirm);
    assert(pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(colour_calls == 1 && dispatched_colour.values[3] == saved.values[4]);
    cue_ui->profile.white_orders[0] = PROFILE_WHITE_WARM_COOL;
    offer_file_playback("Saved colour", binding);
    assert(cue_playback.pending && cue_playback.colour.values[3] == saved.values[3]);
    cancel_cue_confirmation();
    cue_ui->profile.white_orders[0] = PROFILE_WHITE_UNASSIGNED;
    offer_file_playback("Saved colour", binding);
    assert(!cue_playback.pending && !pending_verification && colour_calls == 1);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    choose_colour_fixture();
    lv_tick_inc(ADMIN_IDLE_MS);
    lv_event_send(colour_ui.apply, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.colour_staging && !panel_colour_ui_is_open() && !admin.generation && fixture_profile_saves == 2);
    sign_in_admin_fixture();
    tap_admin_section(ADMIN_MENU_CUES);
    choose_colour_fixture();
    ++fixture_revision;
    lv_event_send(colour_ui.apply, LV_EVENT_SHORT_CLICKED, NULL);
    admin_poll(NULL);
    assert(!admin.colour_staging && !panel_colour_ui_is_open() && fixture_profile_saves == 2);
    panel_profile_t removed = fixture_cue_profile;
    assert(remove_saved_cue(&removed, 0, 0));
    assert(!memcmp(&removed.colours[0], &saved, sizeof(saved)) &&
        panel_profile_cue_playback(&removed, 0, 0)->mode == PROFILE_CUE_COLOUR);
    assert(remove_saved_cue(&removed, 0, 0));
    const profile_cue_colour_t empty = {0};
    for (size_t i = 0; i < PROFILE_MAX_CUES; ++i) assert(!memcmp(&removed.colours[i], &empty, sizeof(empty)));
    assert(!catalogue_reads && !playback_calls && !live_calls && !blank_calls && !intensity_applies && !intensity_releases);
    puts("Native saved Colour cues passed staging-only editing, semantic white roles, persistence, reorder, cancellation, expiry and stale profile refusal with one separately confirmed fake output.");
}

static void icon_clip_mask(lv_event_t *event)
{
    static lv_draw_mask_line_param_t mask;
    static int16_t id;
    if (lv_event_get_code(event) == LV_EVENT_DRAW_MAIN_BEGIN) {
        lv_area_t area; lv_obj_get_coords(lv_event_get_target(event), &area);
        lv_draw_mask_line_points_init(&mask, area.x1 + 14, 0, area.x1 + 14, 480, LV_DRAW_MASK_LINE_SIDE_RIGHT);
        id = lv_draw_mask_add(&mask, NULL);
        assert(id >= 0);
    } else lv_draw_mask_remove_id(id);
}

static void test_icon_clipping(lv_disp_t *display)
{
    assert(LV_COLOR_DEPTH == 16 && art_chevron_right.header.w == 28 && art_chevron_right.header.h == 28);
    static uint8_t rgba[28 * 28 * 3];
    for (size_t i = 0; i < 28 * 28; ++i) {
        rgba[3*i] = rgba[3*i+1] = 255;
        rgba[3*i+2] = art_chevron_right.data[art_chevron_right.header.cf == LV_IMG_CF_ALPHA_8BIT ? i : 3*i+2];
    }
    static const lv_img_dsc_t reference = {.header = {.cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = 28, .h = 28},
        .data_size = sizeof(rgba), .data = rgba};
    lv_obj_t *screen = lv_scr_act();
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    for (unsigned row = 0; row < 2; ++row) for (unsigned column = 0; column < 2; ++column) {
        lv_obj_t *image = panel_image(screen, column ? &reference : &art_chevron_right, PANEL_MUTED);
        lv_obj_set_pos(image, 40 + column * 80, 40 + row * 60);
        if (!row) {
            lv_obj_add_event_cb(image, icon_clip_mask, LV_EVENT_DRAW_MAIN_BEGIN, NULL);
            lv_obj_add_event_cb(image, icon_clip_mask, LV_EVENT_DRAW_MAIN_END, NULL);
        }
    }
    lv_refr_now(display);
    save_native_frame("native-icon-clipping");
    unsigned clipped = 0, plain = 0;
    for (unsigned y = 0; y < 28; ++y) for (unsigned x = 0; x < 28; ++x) {
        clipped += frame[(40+y)*480+40+x].full != frame[(40+y)*480+120+x].full;
        plain += frame[(100+y)*480+40+x].full != frame[(100+y)*480+120+x].full;
    }
    printf("Chevron reference: %u unmasked and %u masked pixel mismatches.\n", plain, clipped);
    assert(plain == 0 && clipped == 0);
}

int main(int argc, char **argv) {
    fixture_commissioning = argc == 2 && !strcmp(argv[1], "native-pixlite-commissioning");
    const bool services = argc==2 && !strcmp(argv[1],"services");
    const bool identify = argc==2 && !strcmp(argv[1],"identify");
    setvbuf(stdout, NULL, _IONBF, 0);
    assert(argc == 1 || argc == 2);
    const bool transitions=argc==2 && !strcmp(argv[1],"page-transitions");
    const bool language_capacity = argc==2 && !strcmp(argv[1],"native-language-capacity");
    const bool language = argc==2 && !strcmp(argv[1],"native-language");
    const bool accent = argc==2 && !strcmp(argv[1],"global-accent");
    const bool logo = argc == 2 && !strcmp(argv[1],"custom-logo");
    const bool no_touch = argc == 2 && strcmp(argv[1], "no-touch") == 0;
    const bool icon_clipping = argc == 2 && strcmp(argv[1], "icon-clipping") == 0;
    const bool start_locked = argc == 2 && strcmp(argv[1], "operator-lock") == 0;
    const bool network_settings = argc == 2 && strcmp(argv[1], "network-settings") == 0;
    const bool network_boot = argc == 2 && strcmp(argv[1], "network-boot") == 0;
    const bool controller_observer = argc == 2 && strcmp(argv[1], "controller-observer") == 0;
    const bool colour_page = argc == 2 && strcmp(argv[1], "colour-page") == 0;
    const bool osc_priority = argc == 2 && strcmp(argv[1], "osc-priority") == 0;
    const bool sleep_settings = argc == 2 && strcmp(argv[1], "sleep-settings") == 0;
    const bool reset = argc == 2 && !strcmp(argv[1], "factory-reset");
    const bool reset_error = argc == 2 && !strcmp(argv[1], "factory-reset-write-error");
    const bool reset_boot_error = argc == 2 && !strcmp(argv[1], "factory-reset-boot-error");
    const bool group_cues = argc == 2 && !strcmp(argv[1],"group-cues");
    fixture_mode_cues = argc == 2 && strcmp(argv[1], "mode-cues") == 0;
    fixture_light_switch = argc == 2 && strcmp(argv[1], "light-switch") == 0;
    const bool edit_mode_cues = argc == 2 && strcmp(argv[1], "edit-mode-cues") == 0;
    const bool edit_colour_cues = argc == 2 && strcmp(argv[1], "edit-colour-cues") == 0;
    fixture_edit_cues = (argc == 2 && strcmp(argv[1], "edit-cues") == 0) || fixture_mode_cues || fixture_light_switch || edit_mode_cues || edit_colour_cues || group_cues;
    fixture_frame_timeout = argc == 2 && strcmp(argv[1], "frame-timeout") == 0;
    fixture_profile_error = argc == 2 && strcmp(argv[1], "profile-error") == 0;
    assert(argc == 1 || start_locked || no_touch || fixture_frame_timeout || fixture_profile_error ||
        fixture_edit_cues || network_settings || network_boot || controller_observer || colour_page || osc_priority || sleep_settings || icon_clipping || reset || reset_error || reset_boot_error || logo || accent || language || language_capacity || transitions || identify || services || fixture_commissioning);
    if(services)fixture_services.http=true;
    if (reset_boot_error) fixture_reset_boot = ESP_FAIL;
    if (reset || reset_error || logo || accent || language) fixture_controllers = 1;
    if(transitions)fixture_controllers=2;
    if(language_capacity){fixture_controllers=PROFILE_MAX_CONTROLLERS;fixture_language=1;}
    if (network_boot) {
        fixture_network_saved = (panel_network_settings_t){.address = 0xc000024d, .mask = 0xffffff00};
    }
    if (network_settings) {
        fixture_link = true;
        fixture_ip = "169.254.25.8";
    }
    if (fixture_edit_cues) fixture_controllers = 1;
    if (fixture_light_switch) fixture_playback_enabled = fixture_link = true;
    if (sleep_settings) fixture_controllers = PROFILE_MAX_CONTROLLERS;
    if (start_locked) {
        fixture_controllers = 1;
        fixture_operator = (profile_operator_policy_t){.generation = 2, .enabled = true};
    }
    lv_init();
    static lv_disp_draw_buf_t buffers;
    static lv_disp_drv_t driver;
    lv_disp_draw_buf_init(&buffers, draw_buffer, NULL, 480 * 30);
    lv_disp_drv_init(&driver);
    driver.hor_res = driver.ver_res = 480;
    driver.draw_buf = &buffers;
    driver.flush_cb = flush;
    lv_disp_t *display = lv_disp_drv_register(&driver);
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = read_touch;
    if (!no_touch) pointer = lv_indev_drv_register(&input);
    if (icon_clipping) { test_icon_clipping(display); return 0; }
    app_main();
    if (fixture_commissioning) { test_native_pixlite_commissioning(); return 0; }
    if (reset_boot_error) {
        assert(!fixture_profile_starts && !fixture_auth_starts && !fixture_ethernet_starts && !boot_decisions && !fixture_reset_requests);
        save_native_frame("native-reset-recovery");
        puts("Incomplete reset blocks profile, authentication, Ethernet and OTA health.");
        return 0;
    }
    assert(boot_decisions == 1 && boot_healthy ==
        (argc == 1 || start_locked || fixture_edit_cues || network_settings || network_boot || controller_observer || colour_page || osc_priority || sleep_settings || reset || reset_error || logo || accent || language || language_capacity || transitions || identify || services));
    if(services){
        sign_in_admin_fixture();tap_admin_section(ADMIN_MENU_NETWORK);assert(network.screen);
        tap_widget(network.services_button);assert(panel_services_ui_is_open());
        assert(!fixture_services_saves&&!lv_obj_has_state(services_ui.enabled,LV_STATE_CHECKED)&&lv_dropdown_get_selected(services_ui.transport)==0);
        save_native_frame("native-services-defaults");
        tap_widget(services_ui.server);assert(services_ui.field&&services_ui.keyboard);
        save_native_frame("native-services-keyboard");
        lv_textarea_set_text(services_ui.input,"http://bad");lv_event_send(services_ui.keyboard,LV_EVENT_READY,NULL);
        assert(services_ui.field&&!fixture_services_saves);label_is(services_ui.field_error,"Use an IPv4 address or DNS hostname.");
        lv_textarea_set_text(services_ui.input,"clock.local");lv_event_send(services_ui.keyboard,LV_EVENT_READY,NULL);
        assert(!services_ui.field&&!strcmp(services_ui.draft.ntp_server,"clock.local")&&!fixture_services_saves);
        tap_widget(services_ui.enabled);tap_widget(services_ui.save);assert(pending_verification==svc_worker);
        pending_verification=NULL;svc_worker(NULL);lv_tick_inc(100);lv_timer_handler();
        assert(fixture_services_saves==1&&fixture_services.http&&fixture_services.ntp_enabled&&!strcmp(fixture_services.ntp_server,"clock.local"));
        save_native_frame("native-services-saved");
        tap_widget(services_ui.back);tap_widget(network.services_button);assert(services_ui.draft.revision==2);
        tap_widget(services_ui.enabled);tap_widget(services_ui.back);assert(fixture_services.ntp_enabled&&fixture_services_saves==1);
        tap_widget(network.services_button);++fixture_generation;lv_tick_inc(100);lv_timer_handler();assert(!panel_services_ui_is_open());
        assert(!playback_calls&&!colour_calls&&!intensity_applies);
        puts("Native network services: defaults, real shared keyboard, invalid hostname, explicit persisted save, cancelled edits and expired authentication pass within 96 KiB with zero controller output.");return 0;
    }
    if(identify){
        const unsigned before=playback_calls;
        const uint32_t revision_before=fixture_revision;
        const bool setup_before=lv_obj_has_flag(setup.surface,LV_OBJ_FLAG_HIDDEN);
        const uint64_t now=(uint64_t)esp_timer_get_time()/1000;
        assert(panel_identify_available());
        assert(panel_identify_offer(1,fixture_generation,now));
        assert(panel_identify_commit(1,true,now));identify_tick(NULL);
        assert(identify_surface && lv_obj_has_flag(wake_screen,LV_OBJ_FLAG_HIDDEN));
        save_native_frame("native-identify-bright");
        touch(100,145,true);touch(100,145,false);
        assert(playback_calls==before && fixture_revision==revision_before);
        lv_tick_inc(500);identify_tick(NULL);
        assert(identify_elapsed>=500 && identify_frame==identify_elapsed/40);
        save_native_frame("native-identify-mid");
        const uint32_t saved_accent=interface_accent;interface_accent=0x3564C8;
        lv_obj_invalidate(identify_surface);save_native_frame_now("native-identify-blue");
        assert(frame[175*480+50].full==lv_color_hex(interface_accent).full);
        interface_accent=saved_accent;
        if(getenv("ADVATEK_TOUCH_ARTIFACT_DIR"))for(unsigned i=0;i<28;++i){
            lv_tick_inc(100);identify_tick(NULL);char name[40];snprintf(name,sizeof(name),"native-identify-motion-%02u",i);save_native_frame_now(name);
        }
        lv_tick_inc(7500);identify_tick(NULL);
        assert(!identify_surface && lv_obj_has_flag(setup.surface,LV_OBJ_FLAG_HIDDEN)==setup_before);
        enter_wake_screen();finish_motion();
        lv_tick_inc(WAKE_DARK_AFTER_MS);sync_backlight();assert(backlight==0);
        const uint64_t sleep_now=(uint64_t)esp_timer_get_time()/1000;
        assert(panel_identify_offer(2,fixture_generation,sleep_now));assert(panel_identify_commit(2,true,sleep_now));identify_tick(NULL);
        assert(identify_surface && backlight>=20 && !lv_obj_has_flag(wake_screen,LV_OBJ_FLAG_HIDDEN));
        touch(100,145,true);touch(100,145,false);assert(!waking);
        lv_tick_inc(PANEL_IDENTIFY_MS);identify_tick(NULL);
        assert(!identify_surface && backlight==0 && !lv_obj_has_flag(wake_screen,LV_OBJ_FLAG_HIDDEN));
        assert(playback_calls==before && fixture_revision==revision_before);
        puts("Identify native overlay: timed pattern, consumed touches, original screen, zero output and sleep brightness restoration passed.");return 0;
    }
    if(transitions){test_page_transitions();return 0;}
    if(language_capacity){
        assert(cue_ui->profile.controller_count==PROFILE_MAX_CONTROLLERS && panel_language_current()==1);
        sign_in_admin_fixture();tap_admin_section(ADMIN_MENU_LANGUAGE);assert(admin.language.screen);
        tap_widget(admin.language.rows[2]);tap_widget(admin.language.save);finish_admin_fixture();update_profile(NULL);
        assert(fixture_language==2 && panel_language_current()==2);save_native_frame("native-spanish-max-roster");
        close_admin();assert(!panel_language_overflows() && !playback_calls && !colour_calls && !intensity_applies);
        puts("Native French boot and saved Spanish pass with the full controller roster and zero output.");return 0;
    }
    if(language){test_native_language();return 0;}
    if(accent){test_global_accent();return 0;}
    if (logo) {
        assert(cue_logo.image && lv_img_get_src(cue_logo.image) == &art_advatek_logo && !cue_logo.pixels);
        save_native_frame("native-logo-default");
        memcpy(fixture_logo, logo_fixture, sizeof(logo_fixture));fixture_logo_size=sizeof(logo_fixture);
        refresh_cue_logo();assert(cue_logo.pixels && cue_logo.revision==1);
        assert(cue_logo.descriptor.header.w==32 && cue_logo.descriptor.header.h==8);
        assert(cue_logo.pixels[0]==0 && cue_logo.pixels[1]==0xf8 && cue_logo.pixels[2]==255);
        uint8_t *allocated=cue_logo.pixels;
        for(unsigned i=0;i<20;++i){fixture_logo[4]++;refresh_cue_logo();assert(cue_logo.pixels==allocated);}
        lv_obj_update_layout(lv_scr_act());
        assert(lv_img_get_zoom(cue_logo.image)==928);
        assert(!lv_obj_has_flag(cue_logo.image,LV_OBJ_FLAG_CLICKABLE));
        save_native_frame("native-logo-custom");
        memset(fixture_logo,0,16);memcpy(fixture_logo,"PLG\1",4);fixture_logo[4]=22;fixture_logo_size=16;
        refresh_cue_logo();assert(!cue_logo.pixels && lv_img_get_src(cue_logo.image)==&art_advatek_logo);
        save_native_frame("native-logo-removed");
        assert(!playback_calls && !live_calls && !blank_calls && !colour_calls && !intensity_applies);
        puts("Custom Cues logo: native RGB565/alpha, 144x29 slot, repeated updates, removal and zero output passed.");return 0;
    }
    if (reset || reset_error) {test_factory_reset(reset_error); return 0;}
    if (sleep_settings) {
        test_sleep_settings();
        return 0;
    }
    if (group_cues) {test_group_cues(); return 0;}
    if (fixture_mode_cues) {
        test_saved_mode_cues();
        return 0;
    }
    if (fixture_light_switch) {
        test_light_switch();
        return 0;
    }
    if (edit_mode_cues) {
        test_edit_mode_cues();
        return 0;
    }
    if (edit_colour_cues) {
        test_edit_colour_cues();
        return 0;
    }
    if (colour_page) {
        test_colour_page();
        return 0;
    }
    if (osc_priority) {
        test_osc_priority();
        puts("OSC opens the mapped cue page, cancels pending colour edits and waits for an in-flight cue.");
        return 0;
    }
    if (controller_observer) {
        test_controller_observer();
        return 0;
    }
    if (network_boot) {
        assert(network_applies == 1 && !network_saves && network.available &&
               fixture_network_active.address == fixture_network_saved.address);
        puts("The confirmed static profile is restored at startup without another write.");
        return 0;
    }
    if (network_settings) {
        open_network(NULL);
        assert(network.screen == NULL && !network_applies);
        label_is(lv_obj_get_child(setup.settings, 0), "Admin settings");
        touch(124,446,true); touch(124,446,false);
        assert(network.screen == NULL && !network_applies);
        enter_admin_fixture();
        finish_admin_fixture();
        tap_admin_section(ADMIN_MENU_NETWORK);
        assert(network.screen != NULL && !network_applies);
        lv_obj_update_layout(network.screen);
        assert(!lv_obj_has_flag(network.screen, LV_OBJ_FLAG_SCROLLABLE));
        for (size_t i = 0; i < 4; ++i) {
            lv_area_t field, message;
            lv_obj_get_coords(network.fields[i], &field);
            lv_obj_get_coords(network.message, &message);
            assert(field.x1 >= 0 && field.x2 < 480 && field.y1 >= 147 &&
                field.y2 < message.y1 && lv_area_get_height(&field) >= 44);
        }
        fixture_link = false;
        lv_dropdown_set_selected(network.mode, 1);
        lv_event_send(network.mode, LV_EVENT_VALUE_CHANGED, NULL);
        lv_event_send(network.fields[1], LV_EVENT_SHORT_CLICKED, NULL);
        assert(network.keypad != NULL);
        lv_obj_update_layout(network.keypad);
        assert(lv_obj_get_width(network.ipv4.octets[0])==88 && lv_obj_get_width(network.ipv4.octets[3])==88);
        network_editor_value("255.0255");
        lv_event_send(network.ipv4.keyboard, LV_EVENT_READY, NULL);
        assert(network.keypad != NULL && strcmp(network.draft[1], "255.255.0.0") == 0);
        network_editor_value("255.0.255.0");lv_event_send(network.ipv4.keyboard,LV_EVENT_READY,NULL);
        assert(network.keypad && !network_applies && !network_saves);
        network_editor_value("255.255.0.0");
        lv_event_send(network.ipv4.keyboard, LV_EVENT_READY, NULL);
        assert(network.keypad == NULL && !network_applies);
        assert(panel_network_reserve());
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!network.running && !network_applies);
        panel_network_release();
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        assert(network.running && !panel_network_reserve());
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL && network_applies == 1 && !network_saves);
        lv_event_send(network.keep, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL && !network_saves);
        lv_tick_inc(PANEL_NETWORK_TRIAL_MS);
        admin_poll(NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_READY && fixture_network_active.automatic && !network_saves);
        fixture_link = true;
        lv_dropdown_set_selected(network.mode, 1);
        lv_event_send(network.fields[0], LV_EVENT_SHORT_CLICKED, NULL);
        assert(network.keypad && !strcmp(lv_label_get_text(lv_obj_get_child(network.keypad, 0)), "IPv4 address"));
        save_native_frame("native-network-ipv4-keypad");
        network_editor_value("10.20.30.40");
        panel_ipv4_select(&network.ipv4,0);
        for(const char *digit="192.0.2.55";*digit;++digit){
            const unsigned key=*digit=='.'?9:*digit=='0'?10:(unsigned)(*digit-'1');
            lv_btnmatrix_set_selected_btn(network.ipv4.keyboard,key);
            lv_event_send(network.ipv4.keyboard,LV_EVENT_VALUE_CHANGED,NULL);
        }
        char entered_ip[16];assert(panel_ipv4_read(&network.ipv4,entered_ip,false) && !strcmp(entered_ip,"192.0.2.55"));
        save_native_frame("native-network-ipv4-entered");
        lv_event_send(network.ipv4.keyboard, LV_EVENT_READY, NULL);
        assert(!network.keypad && !network_saves);
        lv_event_send(network.fields[1], LV_EVENT_SHORT_CLICKED, NULL);
        network_editor_value("255.255.255.0");
        lv_event_send(network.ipv4.keyboard, LV_EVENT_READY, NULL);
        assert(!network.keypad);
        save_native_frame("native-network-four-fields");
        /* Saved controller conflicts refuse apply without changing the active interface. */
        admin_snapshot->controller_count = 1;
        strcpy(admin_snapshot->controllers[0].ip, "192.0.2.55");
        const unsigned applies_before_conflict = network_applies;
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!network.running && network_applies == applies_before_conflict && panel_network_reserve());
        panel_network_release();
        admin_snapshot->controller_count = 0;
        lv_dropdown_set_selected(network.mode, 1);
        lv_event_send(network.mode, LV_EVENT_VALUE_CHANGED, NULL);
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL);
        save_native_frame("native-network-confirmation");
        fixture_acd = PANEL_NETWORK_ACD_CONFLICT;
        admin_poll(NULL);
        assert(network.running && !network_saves);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_READY && fixture_network_active.automatic && !network_saves);
        assert(strstr(lv_label_get_text(network.message), "Address in use"));
        lv_dropdown_set_selected(network.mode, 1);
        strcpy(network.draft[0], "192.0.2.55");
        strcpy(network.draft[1], "255.255.255.0");
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL && !network.address_conflict);
        lv_event_send(network.keep, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_READY && network_saves == 1 &&
               fixture_network_saved.address == 0xc0000237 && !network.leased);
        lv_dropdown_set_selected(network.mode, 0);
        lv_event_send(network.mode, LV_EVENT_VALUE_CHANGED, NULL);
        lv_event_send(network.apply, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL && fixture_network_active.automatic);
        fixture_delay_static = true;
        network.reconciled_ms = network_now(NULL);
        tap_widget(lv_obj_get_child(network.screen, 1));
        admin_poll(NULL);
        finish_admin_fixture();
        assert(network.screen == NULL && network.state.phase == PANEL_NETWORK_RESTORING && network.leased);
        assert(!pending_verification && !fixture_network_active.address && network_saves == 1);
        fixture_network_active = fixture_network_saved;
        fixture_acd = PANEL_NETWORK_ACD_READY;
        fixture_delay_static = false;
        lv_tick_inc(500);
        admin_poll(NULL);
        assert(network.running && pending_verification);
        finish_admin_fixture();
        assert(network.screen == NULL && network.state.phase == PANEL_NETWORK_READY && !network.leased);
        assert(fixture_network_active.address == fixture_network_saved.address && network_saves == 1);
        assert(admin.generation == fixture_generation && admin.menu);
        tap_widget(admin.back);
        assert(!admin.generation && !admin.menu && !visible(admin.surface));
        panel_network_web_command_t command = {
            .operation = PANEL_WEB_APPLY, .generation = fixture_generation, .revision = fixture_revision,
            .settings = {.automatic = true}, .token = "0123456789abcdef0123456789abcdef",
        }, consumed;
        const unsigned saves_before_web = network_saves;
        assert(panel_network_web_offer(&command, network_now(NULL)));
        admin_poll(NULL);
        assert(!network.running && !network.web_owned); /* The response has not completed. */
        assert(panel_network_web_commit(command.token, true, network_now(NULL)));
        admin_poll(NULL);
        assert(network.running && network.web_owned && !panel_network_reserve());
        finish_admin_fixture();
        assert(network.state.phase == PANEL_NETWORK_TRIAL && network_saves == saves_before_web);
        close_admin(); /* A local sign-out does not cancel the browser owner's session. */
        assert(atomic_load(&network.generation) == fixture_generation);
        command.operation = PANEL_WEB_KEEP;
        assert(panel_network_web_offer(&command, network_now(NULL)));
        assert(panel_network_web_commit(command.token, true, network_now(NULL)));
        admin_poll(NULL);
        assert(network.running && network.web_owned);
        finish_admin_fixture();
        assert(!network.web_owned && !network.leased && fixture_network_saved.automatic &&
            network_saves == saves_before_web + 1);
        panel_network_web_snapshot_t web_snapshot;
        assert(panel_network_web_read(fixture_generation, network_now(NULL), &web_snapshot) &&
            web_snapshot.phase == PANEL_WEB_KEPT);
        assert(adar_control_start(true) == ESP_OK);
        sign_in_admin_fixture(); tap_admin_section(ADMIN_MENU_NETWORK); open_adar_ui(NULL);
        assert(adar_ui.screen && !fixture_adar_saves && !fixture_adar_policy.enabled);
        lv_obj_add_state(adar_ui.toggle, LV_STATE_CHECKED);
        lv_textarea_set_text(adar_ui.name, "Unconfirmed name");
        close_adar_ui(); open_adar_ui(NULL);
        assert(!lv_obj_has_state(adar_ui.toggle, LV_STATE_CHECKED) &&
            !strcmp(lv_textarea_get_text(adar_ui.name), "Advatek Touch Panel"));
        lv_obj_add_state(adar_ui.toggle, LV_STATE_CHECKED);
        lv_textarea_set_text(adar_ui.name, "Lobby panel");
        edit_adar_name(NULL); assert(adar_ui.keyboard);
        save_native_frame("native-adar-name-keyboard"); finish_adar_name(NULL);
        lv_event_send(adar_ui.save, LV_EVENT_SHORT_CLICKED, NULL);
        assert(adar_ui.running && !fixture_adar_saves);
        finish_admin_fixture();
        assert(!adar_ui.running && !adar_ui.failed && fixture_adar_saves == 1 && fixture_adar_policy.enabled);
        assert(!strcmp(fixture_adar_policy.name, "Lobby panel") && fixture_adar_policy.epoch == 2);
        save_native_frame("native-adar-discovery");
        assert_header_bounds(lv_obj_get_child(adar_ui.screen, lv_obj_get_child_cnt(adar_ui.screen) - 1));
        assert(lv_obj_get_y(adar_ui.save) == 416 && lv_obj_get_x(adar_ui.save) == 246);
        close_admin();
        const panel_network_settings_t adar_candidate = {.address = 0xc000024d, .mask = 0xffffff00};
        uint32_t adar_ticket;
        uint16_t adar_result;
        const unsigned before_adar = network_saves;
        assert(adar_control_offer(&adar_candidate, fixture_generation, fixture_revision, network_now(NULL), &adar_ticket));
        assert(!adar_control_result(adar_ticket, &adar_result));
        fixture_background_active = true;
        admin_poll(NULL); assert(network.adar_waiting && !network.running && !network.leased);
        fixture_background_active = false;
        admin_poll(NULL); assert(network.running && network.adar_owned);
        for (unsigned step = 0; step < 8 && !adar_control_result(adar_ticket, &adar_result); ++step) {
            if (pending_verification) finish_admin_fixture();
            else { lv_tick_inc(500); admin_poll(NULL); }
        }
        assert(adar_control_result(adar_ticket, &adar_result) && adar_result == 0 &&
            network_saves == before_adar + 1 && fixture_network_saved.address == adar_candidate.address && !network.adar_owned && !network.leased);
        assert(adar_control_offer(&adar_candidate, fixture_generation, fixture_revision, network_now(NULL), &adar_ticket));
        admin_poll(NULL); assert(network.adar_owned && network.running);
        ++fixture_generation; finish_admin_fixture();
        assert(adar_control_result(adar_ticket, &adar_result) && adar_result == 2 &&
            network_saves == before_adar + 1 && !network.adar_owned && !network.leased);
        sign_in_admin_fixture(); tap_admin_section(ADMIN_MENU_NETWORK); open_adar_ui(NULL);
        lv_obj_clear_state(adar_ui.toggle, LV_STATE_CHECKED);
        lv_tick_inc(ADMIN_IDLE_MS);
        lv_event_send(adar_ui.save, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!adar_ui.running && fixture_adar_saves == 1);
        admin_poll(NULL); assert(!adar_ui.screen && !admin.generation);
        assert(!panel_network_web_take(network_now(NULL), &consumed));
        assert(!playback_calls && !live_calls && !blank_calls && !colour_calls && !intensity_applies && !intensity_releases);
        puts("Editable Ethernet address requires admin, conflict checks, readback and Keep. Back returns to Admin and rolls back unconfirmed changes.");
        return 0;
    }
    if (fixture_edit_cues) {
        char original[PROFILE_CUE_ID_BYTES];
        strcpy(original, fixture_cue_profile.pages[0].cues[0].id);
        open_admin_cues(NULL);
        assert(admin.cue_screen == NULL);
        tap_more_or_back();
        touch(230,290,true); touch(230,290,false);
        enter_admin_fixture();
        finish_admin_fixture();
        tap_admin_section(ADMIN_MENU_CUES);
        assert(admin.cue_screen != NULL);
        finish_motion();
        save_native_frame("native-cue-editor");
        lv_dropdown_set_selected(admin.cue_page, 0);
        lv_event_send(admin.cue_page, LV_EVENT_VALUE_CHANGED, NULL);
        touch(290,303,true); touch(290,303,false);
        assert(admin.label_screen != NULL);
        lv_textarea_set_text(admin.label_input, " Invalid");
        lv_event_send(admin.keyboard, LV_EVENT_READY, NULL);
        assert(admin.label_screen != NULL && pending_verification == NULL);
        lv_event_send(admin.keyboard, LV_EVENT_CANCEL, NULL);
        assert(admin.label_screen == NULL && strcmp(admin.label_draft, fixture_cue_profile.pages[0].cues[0].label) == 0);
        touch(290,303,true); touch(290,303,false);
        assert(admin.label_screen != NULL);
        save_native_frame("native-cue-label-keyboard");
        lv_event_send(admin.keyboard, LV_EVENT_CANCEL, NULL);
        assert(!admin.label_screen);
        const profile_cue_visual_t untouched_visual = admin.visual_draft;
        const profile_cue_visual_t neighbour_visual = fixture_cue_profile.visuals[1];
        touch(406,303,true); touch(406,303,false);
        assert(admin.style.screen && !pending_verification);
        finish_motion();
        lv_mem_monitor_t style_heap; lv_mem_monitor(&style_heap);
        assert(style_heap.free_size >= 2048 && lv_mem_test() == LV_RES_OK);
        save_native_frame("native-cue-appearance");
        lv_dropdown_set_selected(admin.style.icon, 7);
        lv_event_send(admin.style.icon, LV_EVENT_VALUE_CHANGED, NULL);
        touch(100,430,true); touch(100,430,false);
        touch(100,430,true); touch(100,430,false);
        assert(!admin.style.screen && !memcmp(&untouched_visual, &admin.visual_draft, sizeof(untouched_visual)));
        finish_motion();
        touch(406,303,true); touch(406,303,false);
        assert(admin.style.screen);
        finish_motion();
        lv_dropdown_set_selected(admin.style.icon, 6);
        lv_dropdown_set_selected(admin.style.accent, 2);
        lv_event_send(admin.style.accent, LV_EVENT_VALUE_CHANGED, NULL);
        assert(lv_img_get_src(admin.style.image) == &art_sliders_h);
        touch(350,430,true); touch(350,430,false);
        touch(350,430,true); touch(350,430,false);
        finish_motion();
        assert(!admin.style.screen && !pending_verification && admin.visual_draft.icon == 6 &&
            admin.visual_draft.fixed && admin.visual_draft.accent == 0xE8E8E8);
        assert(!lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) && admin.cue_screen != NULL);
        assert(!playback_calls && !live_calls && !blank_calls);
        touch(290,303,true); touch(290,303,false);
        assert(admin.label_screen);
        const char *new_label = "WWWWWWWWWWWWWWWWWWWWWWWW";
        lv_textarea_set_text(admin.label_input, new_label);
        lv_event_send(admin.keyboard, LV_EVENT_READY, NULL);
        assert(admin.label_screen == NULL && strcmp(admin.label_draft, new_label) == 0 && pending_verification == NULL);
        lv_dropdown_set_selected(admin.position, 1);
        lv_event_send(admin.position, LV_EVENT_VALUE_CHANGED, NULL);
        lv_dropdown_set_selected(admin.visibility, 1);
        lv_event_send(admin.visibility, LV_EVENT_VALUE_CHANGED, NULL);
        fixture_playback_enabled = fixture_link = true;
        touch(240,354,true); touch(240,354,false);
        assert(admin.action_picker.screen && !pending_verification);
        lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
        assert(media.choosing_binding && pending_verification == media_worker);
        assert(lv_obj_has_flag(media.output, LV_OBJ_FLAG_HIDDEN) && !media.output_sheet);
        label_is(lv_obj_get_child(media.play, 0), "Use selection");
        void (*catalogue_worker)(void *) = pending_verification;
        pending_verification = NULL;
        catalogue_worker(NULL);
        poll_media();
        assert(media.ready && playback_calls == 0 && live_calls == 0 && blank_calls == 0);
        lv_event_send(media.output, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!media.output_sheet && !cue_playback.pending);
        lv_event_send(media.playlists, LV_EVENT_SHORT_CLICKED, NULL);
        lv_obj_t *playlist = lv_obj_get_child(media.list, 0);
        assert(playlist != NULL);
        lv_event_send(playlist, LV_EVENT_SHORT_CLICKED, NULL);
        set_media_repeat(true);
        lv_event_send(media.play, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!media_is_open() && !media.choosing_binding && !media.showing_playlists);
        assert(strcmp(admin.binding_draft.file, "Evening.pl") == 0 && admin.binding_draft.mode == 1);
        assert(strcmp(panel_profile_cue_playback(&fixture_cue_profile, 0, 0)->file, "A.scn") == 0);
        assert(pending_verification == NULL && fixture_revision == 1);
        touch(350,427,true); touch(350,427,false);
        finish_admin_fixture();
        label_is(admin.cue_message, "Cue saved");
        const profile_page_t *page = &fixture_cue_profile.pages[0];
        assert(strcmp(page->cues[1].id, original) == 0 && page->cues[1].visible == 0);
        assert(strcmp(page->cues[1].label, new_label) == 0);
        assert(fixture_cue_profile.visuals[1].icon == 6 && fixture_cue_profile.visuals[1].fixed &&
            fixture_cue_profile.visuals[1].accent == 0xE8E8E8);
        assert(!memcmp(&fixture_cue_profile.visuals[0], &neighbour_visual, sizeof(neighbour_visual)));
        const profile_cue_playback_t *new_binding = panel_profile_cue_playback(&fixture_cue_profile, 0, 1);
        assert(strcmp(new_binding->file, "Evening.pl") == 0 && new_binding->mode == 1 &&
               strcmp(new_binding->mac, "02ABCDEF0001") == 0);
        assert(panel_profile_cue_playback(&fixture_cue_profile, 0, 0)->mode == 1);
        assert(strcmp(panel_profile_cue_playback(&fixture_cue_profile, 1, 0)->file, "C.scn") == 0);
        assert(fixture_cue_profile.playback[0].slot < fixture_cue_profile.playback[1].slot);
        assert(strstr(lv_dropdown_get_options(admin.cue), "Add cue") == NULL);
        assert(lv_obj_has_state(admin.cue_add, LV_STATE_DISABLED));
        update_profile(NULL);
        lv_dropdown_set_selected(admin.cue_page, 1);
        lv_event_send(admin.cue_page, LV_EVENT_VALUE_CHANGED, NULL);
        const unsigned saved_count = fixture_cue_profile.pages[1].cue_count;
        assert(!lv_obj_has_state(admin.cue_add, LV_STATE_DISABLED));
        tap_widget(admin.cue_add);
        assert(lv_dropdown_get_selected(admin.cue) == saved_count);
        label_is(admin.cue_label, "New cue");
        assert(lv_obj_has_state(admin.cue_save, LV_STATE_DISABLED));
        lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
        assert(pending_verification == NULL && fixture_cue_profile.pages[1].cue_count == saved_count);
        lv_event_send(admin.choose_binding, LV_EVENT_SHORT_CLICKED, NULL);
        assert(admin.action_picker.screen && !pending_verification);
        lv_event_send(admin.action_picker.next, LV_EVENT_SHORT_CLICKED, NULL);
        assert(media.choosing_binding && pending_verification == media_worker);
        pending_verification = NULL;
        catalogue_worker(NULL);
        poll_media();
        lv_obj_t *scene = lv_obj_get_child(media.list, 0);
        assert(scene != NULL);
        lv_event_send(scene, LV_EVENT_SHORT_CLICKED, NULL);
        set_media_repeat(false);
        lv_event_send(media.play, LV_EVENT_SHORT_CLICKED, NULL);
        assert(!media_is_open() && fixture_cue_profile.pages[1].cue_count == saved_count);
        lv_dropdown_set_selected(admin.position, 0);
        lv_event_send(admin.position, LV_EVENT_VALUE_CHANGED, NULL);
        lv_event_send(admin.cue_save, LV_EVENT_SHORT_CLICKED, NULL);
        finish_admin_fixture();
        label_is(admin.cue_message, "Cue saved");
        assert(fixture_cue_profile.pages[1].cue_count == saved_count + 1);
        const profile_cue_t *created = &fixture_cue_profile.pages[1].cues[0];
        assert(strcmp(created->id, "cue-1020304010203041") == 0 && created->visible);
        const profile_cue_playback_t *created_binding = panel_profile_cue_playback(&fixture_cue_profile, 1, 0);
        assert(created_binding && strcmp(created_binding->file, "Rainbow.scn") == 0 && !created_binding->mode);
        assert(strcmp(panel_profile_cue_playback(&fixture_cue_profile, 1, 1)->file, "C.scn") == 0);
        update_profile(NULL);
        touch(110,427,true); touch(110,427,false);
        assert(admin.removal.screen != NULL && pending_verification == NULL);
        finish_motion();
        tap_widget(lv_obj_get_child(admin.removal.screen, 2));
        assert(admin.removal.screen == NULL && fixture_cue_profile.pages[1].cue_count == saved_count + 1);
        touch(110,427,true); touch(110,427,false);
        assert(admin.removal.screen != NULL);
        lv_tick_inc(CUE_REMOVAL_MS);
        admin_poll(NULL);
        assert(admin.removal.screen == NULL && pending_verification == NULL);
        label_is(admin.cue_message, "Remove confirmation expired");
        touch(110,427,true); touch(110,427,false);
        finish_motion();
        tap_widget(lv_obj_get_child(admin.removal.screen, 3));
        assert(admin.removal.screen == NULL && pending_verification == admin_store);
        finish_admin_fixture();
        label_is(admin.cue_message, "Cue removed");
        assert(fixture_cue_profile.pages[1].cue_count == saved_count);
        assert(strcmp(panel_profile_cue_playback(&fixture_cue_profile, 1, 0)->file, "C.scn") == 0);
        assert(panel_profile_cue_playback(&fixture_cue_profile, 1, 1) == NULL);
        assert(strcmp(panel_profile_cue_playback(&fixture_cue_profile, 0, 1)->file, "Evening.pl") == 0);
        update_profile(NULL);
        touch(110,427,true); touch(110,427,false);
        assert(admin.removal.screen != NULL);
        ++fixture_revision;
        confirm_cue_removal(NULL);
        assert(admin.removal.screen == NULL && pending_verification == NULL);
        label_is(admin.cue_message, "Profile changed. Reopen Admin settings.");
        lv_dropdown_set_selected(admin.position, 1);
        lv_event_send(admin.position, LV_EVENT_VALUE_CHANGED, NULL);
        touch(350,427,true); touch(350,427,false);
        finish_admin_fixture();
        label_is(admin.cue_message, "Profile changed. Reopen Admin settings.");
        assert(strcmp(page->cues[1].id, original) == 0 && playback_calls == 0 && live_calls == 0 && blank_calls == 0);
        tap_more_or_back();
        assert(admin.cue_screen == NULL && admin.menu && admin.generation == fixture_generation);
        for (unsigned reason = 0; reason < 3; ++reason) {
            close_admin();
            open_admin(NULL);
            enter_admin_fixture();
            finish_admin_fixture();
            tap_admin_section(ADMIN_MENU_CUES);
            assert(admin.cue_screen);
            finish_motion();
            open_cue_style(NULL);
            assert(admin.style.screen && !admin.cue_screen);
            finish_motion();
            const unsigned before_revision = fixture_revision;
            const profile_cue_visual_t saved_visual = fixture_cue_profile.visuals[0];
            lv_dropdown_set_selected(admin.style.icon, 7);
            if (reason == 0) {lv_dropdown_open(admin.style.icon); ++fixture_generation; admin_poll(NULL);}
            else if (reason == 1) {lv_tick_inc(ADMIN_IDLE_MS); admin_poll(NULL);}
            else {++fixture_revision; touch(350,430,true); touch(350,430,false);}
            assert(!admin.style.screen && !admin.cue_screen && !pending_verification);
            assert(fixture_revision == before_revision + (reason == 2));
            assert(!memcmp(&saved_visual, &fixture_cue_profile.visuals[0], sizeof(saved_visual)));
        }
        assert(!playback_calls && !live_calls && !blank_calls);
        puts("Authenticated cue creation, editing and confirmed removal preserve neighbouring bindings without output.");
        return 0;
    }
    if (start_locked) {
        assert(operator_locked && !lv_obj_has_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN));
        save_native_frame("native-operator-lock");
        touch(315,145,true); touch(315,145,false);
        assert(operator_locked && playback_calls == 0);
        puts("Configured operator lock covers the first frame.");
        return 0;
    }
    if (argc == 2) {
        printf("OTA startup refused confirmation in the %s fixture.\n", argv[1]);
        return 0;
    }
    assert(!fixture_link && backlight == initial_panel_brightness);
    lv_refr_now(display);
    assert(!lv_obj_has_flag(setup.surface, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(operator_surface, LV_OBJ_FLAG_HIDDEN));
    const uint32_t setup_background = lv_color_to32(frame[120 * 480 + 240]);
    const int setup_r = (setup_background >> 16) & 255;
    const int setup_g = (setup_background >> 8) & 255;
    const int setup_b = setup_background & 255;
    assert(abs(setup_r - setup_g) <= 1 && abs(setup_b - setup_g) <= 1);
    label_is(setup.message, "Connect an Ethernet cable");
    assert(lv_obj_has_flag(setup.address, LV_OBJ_FLAG_HIDDEN));
    label_is(code_label, "Web access code");
    save_native_frame("native-setup-screen");
    touch(124,446,true); touch(124,446,false);
    assert(!lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN));
    save_native_frame("native-admin-sign-in");
    enter_admin_fixture();
    touch(235,440,true); touch(235,440,false);
    finish_admin_fixture();
    assert(lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) && admin.generation == 0);
    touch(124,446,true); touch(124,446,false);
    enter_admin_fixture();
    finish_admin_fixture();
    label_is(admin.pin, "Administrator signed in");
    assert(admin.generation == fixture_generation && lv_obj_has_flag(admin.keys, LV_OBJ_FLAG_HIDDEN));
    assert(admin.menu && lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_get_child_cnt(admin.menu) == sizeof(admin_sections) / sizeof(admin_sections[0]) && lv_obj_has_state(admin_section_button(ADMIN_MENU_CUES), LV_STATE_DISABLED));
    tap_admin_section(ADMIN_MENU_DISPLAY);
    assert(!lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN));
    const unsigned other_page = initial_cue_page == 0 ? 1 : 0;
    assert(lv_dropdown_get_selected(admin.home) == initial_cue_page);
    lv_dropdown_set_selected(admin.home, other_page);
    lv_event_send(admin.home, LV_EVENT_VALUE_CHANGED, NULL);
    assert(pending_verification == NULL && fixture_home_page < 0 && fixture_idle_minutes == 1);
    lv_slider_set_value(admin.slider, 65, LV_ANIM_OFF);
    lv_event_send(admin.slider, LV_EVENT_VALUE_CHANGED, NULL);
    assert(pending_verification == NULL && fixture_brightness == 0 && backlight == 65);
    label_is(admin.level, "Screen brightness 65%");
    label_is(admin.message, "Preview only. Save to keep changes.");
    save_native_frame("native-display-preview");
    lv_event_send(admin.save, LV_EVENT_CLICKED, NULL);
    assert(admin.saving && fixture_brightness == 0);
    finish_admin_fixture();
    label_is(admin.message, "Display settings saved");
    assert(fixture_brightness == 65 && fixture_home_page == (int)other_page && fixture_idle_minutes == 1);
    tap_widget(admin.back);
    assert(admin.menu && admin.generation == fixture_generation && backlight == 65);
    update_profile(NULL);
    assert(backlight == 65 && cue_ui->index == other_page && cue_ui->profile.idle_minutes == 1);
    tap_admin_section(ADMIN_MENU_DISPLAY);
    lv_dropdown_set_selected(admin.home, initial_cue_page);
    lv_event_send(admin.home, LV_EVENT_VALUE_CHANGED, NULL);
    lv_event_send(admin.save, LV_EVENT_CLICKED, NULL);
    finish_admin_fixture();
    update_profile(NULL);
    assert(backlight == 65 && cue_ui->index == initial_cue_page && cue_ui->profile.idle_minutes == 1);
    lv_slider_set_value(admin.slider, 55, LV_ANIM_OFF);
    lv_event_send(admin.slider, LV_EVENT_VALUE_CHANGED, NULL);
    lv_dropdown_set_selected(admin.home, other_page);
    lv_event_send(admin.home, LV_EVENT_VALUE_CHANGED, NULL);
    ++fixture_revision;
    lv_event_send(admin.save, LV_EVENT_CLICKED, NULL);
    finish_admin_fixture();
    label_is(admin.message, "Profile changed. Reopen Admin settings.");
    assert(fixture_brightness == 65 && fixture_home_page == (int)initial_cue_page && fixture_idle_minutes == 1);
    assert(playback_calls == 0);
    ++fixture_generation;
    admin_poll(NULL);
    assert(lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) && admin.generation == 0);
    fixture_wake = false;
    touch(124,446,true); touch(124,446,false);
    enter_admin_fixture();
    finish_admin_fixture();
    tap_admin_section(ADMIN_MENU_DISPLAY);
    label_is(admin.message, "Adjust display settings, then save");
    lv_slider_set_value(admin.slider, 50, LV_ANIM_OFF);
    lv_event_send(admin.slider, LV_EVENT_VALUE_CHANGED, NULL);
    assert(backlight == 50 && fixture_brightness == 65);
    lv_tick_inc(ADMIN_IDLE_MS);
    admin_poll(NULL);
    assert(lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) && admin.generation == 0);
    assert(backlight == 65);
    fixture_wake = true;
    touch(380,448,true); touch(380,448,false);
    label_is(code_label, "02ABCDEF1234");
    lv_obj_update_layout(code_label);
    lv_area_t code_area, code_button_area;
    lv_obj_get_coords(code_label, &code_area);
    lv_obj_get_coords(lv_obj_get_parent(code_label), &code_button_area);
    assert(code_area.x1 >= code_button_area.x1 && code_area.x2 < code_button_area.x2);
    save_native_frame("native-hardware-web-code");
    assert(code_timer != NULL && code_timer->period == 120000);
    lv_timer_t *ethernet_timer = lv_timer_get_next(NULL);
    while (ethernet_timer != NULL && ethernet_timer->timer_cb != update_ethernet_status) {
        ethernet_timer = lv_timer_get_next(ethernet_timer);
    }
    assert(ethernet_timer != NULL);
    fixture_link = true;
    update_ethernet_status(ethernet_timer);
    label_is(setup.message, "Waiting for an Ethernet address");
    fixture_ip = "169.254.25.7";
    update_ethernet_status(ethernet_timer);
    label_is(setup.address, "http://169.254.25.7");
    label_is(setup.message, "to configure this device\nand connect to PixLite.");
    assert(!strcmp(setup.network, "Subnet mask: 255.255.0.0"));
    save_native_frame("native-setup-autoip-mask");
    fixture_ip = "192.0.2.44";
    fixture_mask = 0xffffff00;
    update_ethernet_status(ethernet_timer);
    label_is(setup.address, "http://192.0.2.44");
    label_is(setup.message, "to configure this device\nand connect to PixLite.");
    assert(!strcmp(setup.network, "Subnet mask: 255.255.255.0"));
    save_native_frame("native-setup-dhcp-mask");
    /* The longest IPv4 URL and mask must remain readable above the access row. */
    fixture_ip = "192.168.100.254";
    fixture_mask = 0xffffffff;
    update_ethernet_status(ethernet_timer);
    lv_obj_update_layout(setup.surface);
    lv_area_t address_area, message_area, network_area, access_area;
    lv_obj_get_coords(setup.address, &address_area);
    lv_obj_get_coords(setup.message, &message_area);
    network_area = setup_network_area(setup.surface);
    lv_obj_get_coords(setup.settings, &access_area);
    lv_point_t address_text;
    lv_txt_get_size(&address_text, lv_label_get_text(setup.address),
        lv_obj_get_style_text_font(setup.address, LV_PART_MAIN), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    assert(address_text.x <= lv_obj_get_content_width(setup.address));
    assert(address_area.x1 >= 16 && address_area.x2 < 464);
    assert(message_area.y1 > address_area.y2 && network_area.y1 > message_area.y2);
    assert(network_area.y2 < access_area.y1 && access_area.y2 < 480);
    assert(setup.network[0]);
    save_native_frame("native-setup-long-address");
    fixture_ip = "169.254.25.7";
    fixture_mask = 0xffff0000;
    update_ethernet_status(ethernet_timer);
    label_is(setup.connect, "Connect to");
    fixture_identity.origin = "https://192.0.2.10";
    update_ethernet_status(ethernet_timer);
    label_is(setup.address, "http://169.254.25.7");
    label_is(setup.connect, "Connect to");
    label_is(setup.message, "to configure this device\nand connect to PixLite.");
    assert(!strcmp(setup.network, "Subnet mask: 255.255.0.0"));
    label_is(more.access_address, "http://169.254.25.7");
    label_is(more.access_network, "to configure this device\nand connect to PixLite.");
    assert(!lv_obj_has_flag(setup.address, LV_OBJ_FLAG_HIDDEN));
    fixture_identity.origin = "https://169.254.25.7";
    web_start_result = ESP_FAIL;
    update_ethernet_status(ethernet_timer);
    label_is(setup.address, "169.254.25.7");
    label_is(setup.message, "Web setup unavailable");
    assert(!strcmp(setup.network, "Subnet mask: 255.255.0.0"));
    web_start_result = ESP_OK;
    update_ethernet_status(ethernet_timer);
    label_is(setup.address, "http://169.254.25.7");
    fixture_link = false;
    update_ethernet_status(ethernet_timer);
    assert(lv_obj_has_flag(setup.address, LV_OBJ_FLAG_HIDDEN));
    label_is(setup.address, "");
    assert(!strcmp(setup.network, ""));
    lv_tick_inc(60000);
    check_idle(NULL);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    touch(110,145,true);
    assert(!lv_obj_has_flag(ethernet_label, LV_OBJ_FLAG_HIDDEN));
    fixture_controllers = 1;
    fixture_revision++;
    update_profile(NULL);
    lv_refr_now(display);
    touch(110,145,false);
    assert(lv_obj_has_flag(setup.surface, LV_OBJ_FLAG_HIDDEN));
    assert(!lv_obj_has_flag(operator_surface, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(ethernet_label, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(more.address, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(devices.open, LV_OBJ_FLAG_HIDDEN));
    label_is(cue_ui->status, "Cue playback is unavailable");
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    assert(code_timer == NULL && lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    save_native_frame("native-cue-page");
    tap_more_or_back();
    assert(!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    fixture_link = true;
    update_ethernet_status(ethernet_timer);
    label_is(more.address, "http://169.254.25.7");
    save_native_frame("native-more-menu");
    touch(230,220,true); touch(230,220,false);
    assert(!lv_obj_has_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN) && code_timer == NULL);
    label_is(more.access_address, "http://169.254.25.7");
    assert(!lv_obj_has_flag(more.access_address, LV_OBJ_FLAG_HIDDEN));
    label_is(more.code, "");
    touch(230,251,true); touch(230,251,false);
    label_is(more.code, "Code: 02ABCDEF1234");
    save_native_frame("native-web-access");
    assert(code_timer != NULL && code_timer->user_data == more.code && code_timer->period == 120000);
    lv_timer_ready(code_timer);
    lv_timer_handler();
    assert(code_timer == NULL && !lv_obj_has_flag(more.reveal, LV_OBJ_FLAG_HIDDEN));
    label_is(more.code, "");
    touch(230,251,true); touch(230,251,false);
    assert(code_timer != NULL);
    fixture_initial_code = false;
    update_profile(NULL);
    assert(code_timer == NULL && lv_obj_has_flag(more.reveal, LV_OBJ_FLAG_HIDDEN));
    label_is(more.code, "Use your configured web access code.");
    touch(230,251,true); touch(230,251,false);
    assert(code_timer == NULL);
    touch(403,34,true); touch(403,34,false);
    assert(lv_obj_has_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN));
    fixture_initial_code = true;
    touch(230,290,true); touch(230,290,false);
    assert(!lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN));
    assert(code_timer == NULL && admin.generation == 0);
    touch(235,440,true); touch(235,440,false);
    assert(lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN));
    assert(!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    fixture_link = false;
    update_ethernet_status(ethernet_timer);
    label_is(more.address, "Ethernet: no link");
    touch(230,220,true); touch(230,220,false);
    label_is(more.access_address, "Ethernet: no link");
    touch(230,251,true); touch(230,251,false);
    assert(code_timer != NULL);
    enter_wake_screen();
    assert(!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN));
    assert(!lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    assert(code_timer == NULL && backlight == 65);
    finish_motion();
    save_native_frame("native-screensaver");
    assert(frame[10 * 480 + 10].full == lv_color_hex(0x202022).full);
    assert(frame[380 * 480 + 240].full == lv_color_hex(PANEL_BACKGROUND).full);
    lv_tick_inc(59999 - lv_tick_elaps(wake_started_at));
    check_idle(NULL);
    assert(backlight == 65);
    lv_tick_inc(1);
    check_idle(NULL);
    assert(backlight == 65 && lv_anim_get(wake_screen, apply_backlight) != NULL);
    lv_tick_inc(100);
    lv_anim_refr_now();
    assert(backlight > 10 && backlight < 65);
    finish_motion();
    assert(backlight == 10);
    lv_tick_inc(WAKE_DARK_AFTER_MS - 1 - lv_tick_elaps(wake_started_at));
    check_idle(NULL);
    assert(backlight == 10);
    lv_tick_inc(1);
    check_idle(NULL);
    assert(backlight == 0 && fixture_brightness == 65 && lv_anim_get(wake_screen, apply_backlight) == NULL);
    fixture_brightness = 57;
    fixture_revision++;
    update_profile(NULL);
    assert(backlight == 0);
    touch(230,118,true);
    assert(backlight == 57);
    finish_motion(); touch(230,118,false);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    assert(!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    tap_more_or_back();
    assert(lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    label_is(cue_ui->status, "Cue playback is unavailable");
    assert(playback_calls == 0);
    /* Coalesced input must still classify displacement on the release sample. */
    const lv_color_t idle_border = lv_obj_get_style_border_color(cue_ui->buttons[1], LV_PART_MAIN);
    touch(335,145,true);
    assert(lv_obj_get_style_bg_opa(cue_ui->buttons[1], LV_PART_MAIN) == LV_OPA_COVER);
    assert(lv_obj_get_style_border_color(cue_ui->buttons[1], LV_PART_MAIN).full == idle_border.full);
    touch(95,145,false);
    label_is(cue_ui->name, "After hours");
    label_is(cue_ui->status, "Cue playback is unavailable");
    finish_motion();
    touch(100,145,true); touch(305,145,false);
    label_is(cue_ui->name, "Main cues");
    label_is(cue_ui->status, "Cue playback is unavailable");
    finish_motion();
    touch(110,145,true); touch(142,145,false);
    label_is(cue_ui->status, "Cue playback is unavailable");
    touch(110,145,true); touch(115,218,false);
    label_is(cue_ui->status, "Cue playback is unavailable");
    touch(335,145,true); touch(280,145,true); touch(95,145,true);
    assert(lv_obj_get_style_translate_x(cue_ui->grid, 0) < 0);
    touch(95,145,false);
    label_is(cue_ui->name, "After hours");
    label_is(cue_ui->status, "Cue playback is unavailable");
    assert(lv_obj_get_style_translate_x(cue_ui->grid, 0) == CUE_ENTER_PX);
    finish_motion();
    touch(100,145,true); touch(100,145,false);
    label_is(cue_ui->status, "No controller assigned: Warm white");
    label_is(cue_ui->targets[0], "No controller assigned");
    touch(100,145,true); touch(180,145,true); touch(305,145,true); touch(305,145,false);
    label_is(cue_ui->name, "Main cues");
    label_is(cue_ui->status, "No controller assigned: Warm white");
    finish_motion();
    touch(110,145,true); touch(142,145,true); touch(142,145,false);
    label_is(cue_ui->name, "Main cues");
    label_is(cue_ui->status, "No controller assigned: Warm white");
    finish_motion();
    touch(110,145,true); touch(115,218,true); touch(115,218,false);
    label_is(cue_ui->status, "No controller assigned: Warm white");
    touch(110,145,true); touch(182,145,true); lv_tick_inc(1100); touch(182,145,false);
    label_is(cue_ui->name, "Main cues");
    label_is(cue_ui->status, "No controller assigned: Warm white");
    finish_motion();
    touch(110,145,true); touch(110,145,false);
    label_is(cue_ui->status, "No controller assigned: Welcome");
    lv_disp_trig_activity(display); lv_tick_inc(59999); check_idle(NULL);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    lv_tick_inc(1); check_idle(NULL); finish_motion();
    assert(!lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_get_style_opa(wake_screen, 0) == LV_OPA_COVER);
    touch(315,145,true); touch(315,145,false);
    assert(waking);
    touch(315,145,true); finish_motion(); touch(315,145,false);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    label_is(cue_ui->status, "No controller assigned: Welcome");
    touch(315,145,true); touch(315,145,false);
    label_is(cue_ui->status, "No controller assigned: Evening");
    strcpy(cue_ui->profile.pages[0].cues[1].id, "cue-0123456789abcdef");
    cue_ui->profile.playback_count = 1;
    cue_ui->profile.playback[0] = (profile_cue_playback_t){
        .slot = 1, .mac = "02ABCDEF0001", .file = "Evening.pl", .mode = 1,
    };
    render_cue_page();
    lv_refr_now(display);
    touch(315,145,true); touch(315,145,false);
    label_is(cue_ui->status, "Cue playback is unavailable");
    assert(cue_ui->selected == NULL);
    fixture_playback_enabled = true;
    fixture_link = true;
    cue_ui->profile.controllers[0] = (profile_controller_t){
        .mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "PixLite A4-S Mk3",
    };
    touch(315,145,true); touch(285,145,true); touch(285,145,false);
    assert(!cue_playback.pending && pending_verification == NULL && playback_calls == 0);
    touch(315,145,true); touch(315,145,false);
    assert(cue_playback.pending && pending_verification == NULL);
    label_is(cue_playback.detail, "Evening\nPixLite A4-S Mk3\n\nEvening.pl\nLoop until stopped");
    lv_refr_now(display);
    touch(350,440,true); touch(320,440,true); touch(350,440,true); touch(350,440,false);
    assert(cue_playback.pending && pending_verification == NULL && playback_calls == 0);
    touch(132,440,true); touch(132,440,false);
    assert(!cue_playback.pending && pending_verification == NULL);
    lv_refr_now(display);
    touch(315,145,true); touch(315,145,false);
    assert(cue_playback.pending);
    lv_tick_inc(30000);
    poll_cue_playback(NULL);
    assert(!cue_playback.pending && pending_verification == NULL);
    lv_refr_now(display);
    touch(315,145,true); touch(315,145,false);
    assert(cue_playback.pending);
    lv_refr_now(display);
    touch(350,440,true); touch(350,440,false);
    assert(cue_playback.running && !cue_playback.pending && playback_calls == 0);
    void (*worker)(void *) = pending_verification;
    assert(worker != NULL);
    pending_verification = NULL;
    worker(NULL);
    poll_cue_playback(NULL);
    assert(!cue_playback.running && playback_calls == 1);
    label_is(cue_ui->status, "Controller readback confirmed playback");
    tap_more_or_back();
    assert(!lv_obj_has_flag(more.last, LV_OBJ_FLAG_HIDDEN));
    tap_widget(more.last);
    assert(!lv_obj_has_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN));
    assert(strstr(lv_label_get_text(more.result_detail), "Controller readback confirmed playback"));
    assert(strstr(lv_label_get_text(more.result_detail), "Evening.pl"));
    panel_last_action_t action_snapshot;
    assert(panel_read_last_action(fixture_revision, fixture_generation, &action_snapshot));
    assert(strcmp(action_snapshot.binding.file, "Evening.pl") == 0);
    assert(!panel_read_last_action(fixture_revision, fixture_generation + 1, &action_snapshot));
    assert(playback_calls == 1 && pending_verification == NULL);
    tap_more_or_back();
    assert(lv_obj_has_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN));
    tap_more_or_back();
    assert(lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    lv_refr_now(display);
    touch(315,145,true); touch(315,145,false);
    assert(cue_playback.pending);
    lv_refr_now(display);
    touch(350,440,true); touch(350,440,false);
    assert(cue_playback.running && pending_verification == worker);
    pending_verification = NULL;
    ++fixture_generation;
    worker(NULL);
    poll_cue_playback(NULL);
    assert(!cue_playback.running && playback_calls == 1);
    label_is(cue_ui->status, "Playback blocked before sending");
    assert(lv_obj_has_flag(more.last, LV_OBJ_FLAG_HIDDEN));
    lv_refr_now(display);
    touch(315,145,true); touch(315,145,false);
    assert(cue_playback.pending);
    lv_refr_now(display);
    touch(350,440,true); touch(350,440,false);
    assert(cue_playback.running && pending_verification == worker);
    pending_verification = NULL;
    fixture_playback_result = PIXLITE_PLAY_UNKNOWN;
    worker(NULL);
    poll_cue_playback(NULL);
    poll_cue_playback(NULL);
    assert(!cue_playback.running && pending_verification == NULL && playback_calls == 2);
    label_is(cue_ui->status, "Playback outcome unknown. Check controller.");
    tap_more_or_back();
    tap_widget(more.last);
    assert(!lv_obj_has_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN));
    assert(strstr(lv_label_get_text(more.result_detail), "Playback outcome unknown. Check controller."));
    tap_more_or_back();
    tap_more_or_back();
    assert(playback_calls == 2 && pending_verification == NULL);
    sync_navigation(); tap_widget(navigation.buttons[NAV_CONTROLS]);
    assert(media_is_open() && pending_verification == media_worker && playback_calls == 2);
    assert(lv_anim_get(media.surface, page_heading_opacity) != NULL && lv_obj_get_style_opa(media.surface, 0) == LV_OPA_COVER);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(catalogue_reads == 1 && media.ready && lv_obj_get_child_cnt(media.list) == 1);
    assert(!cue_ui->media_missing[1]);
    const size_t available_cues = lv_obj_get_child_cnt(cue_ui->grid);
    const profile_cue_playback_t retained_binding = cue_ui->profile.playback[0];
    label_is(lv_obj_get_child(lv_obj_get_child(media.list, 0), 0), "Rainbow");
    tap_widget(media.playlists);
    label_is(lv_obj_get_child(lv_obj_get_child(media.list, 0), 0), "Evening");
    assert(lv_anim_get(media.list, surface_opacity) != NULL);
    lv_refr_now(display);
    lv_area_t row, name;
    lv_obj_t *playlist_row = lv_obj_get_child(media.list, 0);
    lv_obj_get_coords(playlist_row, &row);
    lv_obj_get_coords(lv_obj_get_child(playlist_row, 0), &name);
    assert(abs((name.y1 + name.y2) - (row.y1 + row.y2)) <= 1);
    const int row_x = (row.x1 + row.x2) / 2, row_y = (row.y1 + row.y2) / 2;
    touch(row_x,row_y,true); touch(row_x,row_y,false);
    assert(media.selected == 1 && playback_calls == 2);
    finish_motion();
    save_native_frame("native-scenes-playlists");
    tap_widget(media.playlists);
    assert(media.selected == 1 && lv_anim_get(media.list, surface_opacity) == NULL && playback_calls == 2);
    lv_area_t play_bounds; lv_obj_get_coords(media_selected_action(true), &play_bounds);
    const int play_x = (play_bounds.x1 + play_bounds.x2) / 2, play_y = (play_bounds.y1 + play_bounds.y2) / 2;
    touch(play_x, play_y, true); touch(play_x - 30, play_y, true); touch(play_x - 30, play_y, false);
    assert(!cue_playback.pending && playback_calls == 2);
    tap_widget(media_selected_action(true));
    assert(cue_playback.pending && playback_calls == 2 && pending_verification == NULL);
    save_native_frame("native-playback-confirmation");
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker);
    pending_verification = NULL;
    fixture_playback_result = PIXLITE_PLAY_VERIFIED;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(playback_calls == 3);
    label_is(media.status, "Controller readback confirmed playback");
    tap_widget(media.output);
    assert(media.output_sheet && playback_calls == 3 && !cue_playback.pending && !pending_verification);
    const size_t selected_before_output_read = media.selected;
    assert(selected_before_output_read < media.catalogue.count);
    lv_refr_now(display);
    assert(lv_obj_has_state(media.live, LV_STATE_DISABLED));
    touch(122,438,true); touch(122,438,false);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    label_is(media.mode, "Last read: Playback");
    touch(355,230,true); touch(355,230,false);
    assert(cue_playback.pending && cue_playback.action == PIXLITE_ACTION_LIVE && live_calls == 0);
    touch(130,440,true); touch(130,440,false);
    assert(!cue_playback.pending && live_calls == 0);
    touch(355,230,true); touch(355,230,false);
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker && live_calls == 0);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(live_calls == 1 && lv_obj_has_state(media.live, LV_STATE_DISABLED));
    label_is(media.output_status, "Controller readback confirmed Live");
    fixture_read_mode = "live";
    touch(122,438,true); touch(122,438,false);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    label_is(media.mode, "Last read: Live");
    assert(!lv_obj_has_state(media.blank, LV_STATE_DISABLED) && lv_obj_has_state(media.live, LV_STATE_DISABLED));
    touch(125,230,true); touch(125,230,false);
    assert(cue_playback.pending && cue_playback.action == PIXLITE_ACTION_BLANK && blank_calls == 0);
    touch(130,440,true); touch(130,440,false);
    assert(!cue_playback.pending && blank_calls == 0);
    touch(125,230,true); touch(125,230,false);
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker && blank_calls == 0);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(blank_calls == 1 && lv_obj_has_state(media.blank, LV_STATE_DISABLED));
    label_is(media.output_status, "Controller readback confirmed Blank");
    fixture_read_mode = "playback";
    fixture_read_operation = "Blank";
    touch(122,438,true); touch(122,438,false);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    label_is(media.mode, "Last read: Playback (Blank)");
    assert(lv_obj_has_state(media.blank, LV_STATE_DISABLED) && !lv_obj_has_state(media.live, LV_STATE_DISABLED));
    fixture_read_operation = NULL;
    touch(355,438,true); touch(355,438,false);
    assert(media.diagnostics && !pending_verification && diagnostic_reads == 0);
    lv_refr_now(display);
    touch(240,438,true); touch(240,438,false);
    assert(pending_verification == media_worker && media.read == MEDIA_READ_DIAGNOSTICS);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    const char *statistics = lv_label_get_text(media.diagnostic_text);
    assert(media.diagnostic_valid && diagnostic_reads == 1 && strstr(statistics, "192.0.2.44"));
    assert(strstr(statistics, "Temperature  -2.5 C") && strstr(statistics, "CPU  0%"));
    assert(strstr(statistics, "1. Up  100 Mbps  Full duplex") && strstr(statistics, "8. Down"));
    assert(!strstr(statistics, "1000") && !strstr(statistics, "Half duplex"));
    save_native_frame("native-controller-diagnostics");
    lv_refr_now(display);
    lv_area_t diagnostic_bounds;
    lv_obj_get_coords(media.diagnostic_text, &diagnostic_bounds);
    assert(diagnostic_bounds.y2 < 416 && diagnostic_bounds.x2 < 480);
    assert(playback_calls == 3 && blank_calls == 1 && live_calls == 1);
    lv_tick_inc(30000);
    poll_media();
    assert(!media.diagnostic_valid && !pending_verification);
    label_is(media.diagnostic_text, "Readings expired. Refresh for a new sample.");
    /* Re-read explicitly before independently exercising link-loss invalidation. */
    read_media_diagnostics(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL; media_worker(NULL); poll_media();
    fixture_link = false;
    poll_media();
    assert(!media.diagnostic_valid);
    assert(media.cached && !media.ready && lv_obj_get_child_cnt(media.list) == 0);
    label_is(media.diagnostic_text, "Ethernet disconnected. Refresh after reconnecting.");
    fixture_link = true;
    touch(412,32,true); touch(412,32,false);
    assert(!media.diagnostics && media.output_sheet);
    const unsigned intensity_target = lv_dropdown_get_selected(media.target);
    char saved_model[64]; strcpy(saved_model, cue_ui->profile.controllers[intensity_target].model);
    memset(cue_ui->profile.controllers[intensity_target].model, 'W', 63);
    cue_ui->profile.controllers[intensity_target].model[63] = 0;
    touch(125,374,true); touch(125,374,false);
    assert(media.intensity.sheet && !pending_verification && lv_obj_has_state(media.intensity.apply, LV_STATE_DISABLED));
    lv_obj_update_layout(media.intensity.sheet);
    lv_area_t title_area;
    lv_obj_get_coords(lv_obj_get_child(media.intensity.sheet, 2), &title_area);
    assert(title_area.y2 < 120 && title_area.x2 <= 464);
    save_native_frame("native-long-intensity-title");
    strcpy(cue_ui->profile.controllers[intensity_target].model, saved_model);
    lv_refr_now(display);
    touch(334,26,true); touch(334,26,false);
    assert(pending_verification == media_worker && media.read == MEDIA_READ_INTENSITY);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.intensity.valid && media.intensity.count == 2 && media.intensity.outputs[1] == 3);
    label_is(media.intensity.readback, "High programmed priority\nLive 160/255   Programmed 96/255");
    save_native_frame("native-intensity");
    assert_header_bounds(lv_obj_get_child(media.intensity.sheet, 1));
    assert_footer_pair(media.intensity.release, media.intensity.apply);
    lv_tick_inc(30000);
    lv_event_send(media.intensity.apply, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!cue_playback.pending && !pending_verification && !intensity_applies);
    poll_media();
    assert(!media.intensity.valid && lv_obj_has_state(media.intensity.apply, LV_STATE_DISABLED));
    label_is(media.intensity.readback, "Intensity readback unavailable");
    save_native_frame("native-intensity-expired");
    read_media_intensity(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL; media_worker(NULL); poll_media();
    lv_dropdown_set_selected(media.intensity.output, 1);
    lv_event_send(media.intensity.output, LV_EVENT_VALUE_CHANGED, NULL);
    assert(lv_obj_has_state(media.intensity.release, LV_STATE_DISABLED));
    lv_event_send(media.intensity.release, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!cue_playback.pending);
    lv_dropdown_set_selected(media.intensity.output, 0);
    lv_event_send(media.intensity.output, LV_EVENT_VALUE_CHANGED, NULL);
    lv_slider_set_value(media.intensity.slider, 70, LV_ANIM_OFF);
    lv_event_send(media.intensity.slider, LV_EVENT_VALUE_CHANGED, NULL);
    label_is(media.intensity.requested, "Requested 70%");
    assert(!cue_playback.pending && !pending_verification && !intensity_applies);
    tap_widget(media.intensity.apply);
    assert(cue_playback.pending && strstr(lv_label_get_text(cue_playback.detail), "Pixels at 70%"));
    touch(130,440,true); touch(130,440,false);
    assert(!cue_playback.pending && !pending_verification && !intensity_applies);
    tap_widget(media.intensity.apply);
    lv_event_send(cue_playback.confirm, LV_EVENT_SHORT_CLICKED, NULL);
    assert(cue_playback.pending && !pending_verification);
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker && !media.intensity.valid);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    label_is(media.intensity.message, "Controller readback confirmed intensity");
    assert(intensity_applies == 1 && !intensity_releases && lv_obj_has_state(media.intensity.apply, LV_STATE_DISABLED));
    touch(334,26,true); touch(334,26,false);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    tap_widget(media.intensity.release);
    assert(cue_playback.pending && strstr(lv_label_get_text(cue_playback.detail), "Pixels returns to low programmed priority"));
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker);
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    label_is(media.intensity.message, "Controller readback confirmed release");
    assert(intensity_applies == 1 && intensity_releases == 1);
    touch(334,26,true); touch(334,26,false);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    tap_widget(media.intensity.release);
    touch(350,440,true); touch(350,440,false);
    assert(pending_verification == play_cue_worker);
    touch(412,32,true); touch(412,32,false);
    assert(!media.intensity.sheet && media.output_sheet && !cue_authorized(NULL));
    pending_verification = NULL;
    play_cue_worker(NULL);
    poll_cue_playback(NULL);
    assert(intensity_releases == 1);
    label_is(media.output_status, "Intensity action blocked before sending");
    assert(!lv_obj_has_flag(media.power_button, LV_OBJ_FLAG_HIDDEN));
    cue_ui->profile.power_page_enabled = 0;
    update_output_controls();
    assert(lv_obj_has_flag(media.power_button, LV_OBJ_FLAG_HIDDEN));
    open_media_power(NULL);
    assert(!media.power.sheet && !pending_verification);
    cue_ui->profile.power_page_enabled = 1;
    update_output_controls();
    touch(354,374,true); touch(354,374,false);
    assert(media.power.sheet && !pending_verification && !power_reads);
    lv_refr_now(display);
    touch(240,438,true); touch(240,438,false);
    assert(pending_verification == media_worker && media.read == MEDIA_READ_POWER);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.power.valid && power_reads == 1 && playback_calls == 3);
    const char *summary = lv_label_get_text(lv_obj_get_child(media.power.readings, 0));
    assert(strstr(summary, "Current: 10.00 A    Power: 120.00 W"));
    assert(strstr(summary, "B1 voltage: 12.00 V") && strstr(summary, "B2 voltage: 12.00 V"));
    const char *ports_text = lv_label_get_text(lv_obj_get_child(media.power.readings, 1));
    assert(strstr(ports_text, "1.  0.00 A    Output active") && strstr(ports_text, "2.  8.00 A    Overcurrent trip"));
    save_native_frame("native-power-fuses");
    lv_mem_monitor_t power_memory;
    lv_mem_monitor(&power_memory);
    printf("Power view before draw: %u free, largest block %u.\n", (unsigned)power_memory.free_size, (unsigned)power_memory.free_biggest_size);
    lv_refr_now(display);
    lv_area_t readings_bounds;
    lv_obj_get_coords(media.power.readings, &readings_bounds);
    assert(frame[(readings_bounds.y1 + 140) * 480 + readings_bounds.x1 + 32].full == lv_color_hex(0x364047).full);
    assert(frame[(readings_bounds.y1 + 192) * 480 + readings_bounds.x1 + 32].full == lv_color_hex(0xec5c58).full);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(media.power.readings); ++i) {
        lv_area_t bounds;
        lv_obj_get_coords(lv_obj_get_child(media.power.readings, i), &bounds);
        assert(bounds.x1 >= readings_bounds.x1 && bounds.x2 <= readings_bounds.x2);
        assert(bounds.y1 >= readings_bounds.y1 && bounds.y2 <= readings_bounds.y2);
    }
    assert(lv_obj_has_state(media.power.previous, LV_STATE_DISABLED) && lv_obj_has_state(media.power.next, LV_STATE_DISABLED));
    assert(lv_obj_has_flag(media.power.next, LV_OBJ_FLAG_HIDDEN));
    fixture_link = false;
    poll_media();
    assert(!media.power.valid && lv_obj_get_child_cnt(media.power.readings) == 0);
    fixture_link = true;
    fixture_large_power = true;
    refresh_media_power(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.power.valid && power_reads == 2 && !lv_obj_has_flag(media.power.next, LV_OBJ_FLAG_HIDDEN));
    summary = lv_label_get_text(lv_obj_get_child(media.power.readings, 0));
    assert(strstr(summary, "Current: Unavailable    Power: Unavailable"));
    assert(strstr(summary, "Bank voltage: 12.00 V") && !strstr(summary, "B1"));
    for (unsigned i = 0; i < 5; ++i) lv_event_send(media.power.next, LV_EVENT_SHORT_CLICKED, NULL);
    label_is(media.power.message, "Page 6 of 6");
    label_is(lv_obj_get_child(media.power.readings, 1), "16.  Unavailable    Fuse blown");
    assert(lv_obj_has_state(media.power.next, LV_STATE_DISABLED));
    assert(!pending_verification && power_reads == 2 && playback_calls == 3);
    lv_tick_inc(POWER_SAMPLE_MS);
    poll_media();
    assert(!media.power.valid && lv_obj_get_child_cnt(media.power.readings) == 0);
    refresh_media_power(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    lv_tick_inc(POWER_SAMPLE_MS);
    poll_media();
    assert(!media.power.valid && lv_obj_get_child_cnt(media.power.readings) == 0);
    fixture_large_power = false;
    touch(412,32,true); touch(412,32,false);
    assert(!media.power.sheet && media.output_sheet && !pending_verification);
    touch(412,32,true); touch(412,32,false);
    assert(media_is_open() && !media.output_sheet && media.selected == SIZE_MAX);
    assert(catalogue_reads == 1 && output_status_reads == 3);
    touch(412,32,true); touch(412,32,false);
    assert(!media_is_open());
    sync_navigation(); tap_widget(navigation.buttons[NAV_CONTROLS]);
    assert(pending_verification == media_worker);
    touch(412,32,true); touch(412,32,false);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(!media_is_open() && !media.ready && !media.pending_catalogue &&
        catalogue_reads == 1 && playback_calls == 3 && blank_calls == 1);
    sync_navigation(); tap_widget(navigation.buttons[NAV_CONTROLS]);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.ready && media.cached);
    read_media(NULL);
    assert(!media.ready && lv_obj_get_child_cnt(media.list) == 1 && lv_obj_has_state(media.play, LV_STATE_DISABLED));
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    fixture_catalogue_result = PIXLITE_VERIFY_TRANSPORT;
    media_worker(NULL);
    poll_media();
    assert(!media.ready && media.cached && strstr(lv_label_get_text(media.status), "Cached media only"));
    assert(strstr(lv_label_get_text(media.status), "connection failed"));
    assert_media_layout();
    save_native_frame("native-cached-media-failure");
    assert(lv_obj_get_style_bg_color(media.play, LV_PART_MAIN).full != lv_color_hex(PANEL_ORANGE).full);
    assert(lv_obj_get_style_text_color(media.play, LV_PART_MAIN).full == lv_color_hex(PANEL_MUTED).full);
    const struct { pixlite_verify_result_t result; const char *reason; } failures[] = {
        {PIXLITE_VERIFY_PASSWORD, "Enable touchscreen credentials"},
        {PIXLITE_VERIFY_OPERATOR, "Enable Operator access"},
        {PIXLITE_VERIFY_IDENTITY, "Controller identity mismatch"},
        {PIXLITE_VERIFY_PROTOCOL, "Controller response invalid"},
        {PIXLITE_VERIFY_BUSY, "Controller busy"},
        {PIXLITE_VERIFY_UNAVAILABLE, "Set the panel clock"},
    };
    for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); ++i) {
        fixture_catalogue_result = failures[i].result;
        read_media(NULL);
        assert(pending_verification == media_worker);
        pending_verification = NULL;
        media_worker(NULL);
        poll_media();
        assert(!media.ready && media.cached && lv_obj_has_state(media.play, LV_STATE_DISABLED));
        assert(strstr(lv_label_get_text(media.status), failures[i].reason));
        assert(strstr(lv_label_get_text(media.status), "Cached media only"));
        assert_media_layout();
        play_selected_media(NULL);
        assert(!cue_playback.pending && playback_calls == 3 && live_calls == 1 && blank_calls == 1);
    }
    save_native_frame("native-clock-readback-blocker");
    assert(!cue_ui->media_missing[1] && lv_obj_get_child_cnt(cue_ui->grid) == available_cues);
    label_is(lv_obj_get_child(lv_obj_get_child(media.list, 0), 0), "Evening");
    assert(!lv_obj_has_flag(lv_obj_get_child(media.list, 0), LV_OBJ_FLAG_CLICKABLE));
    play_selected_media(NULL);
    assert(!cue_playback.pending && playback_calls == 3);
    read_media(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    fixture_catalogue_result = PIXLITE_VERIFY_OK;
    fixture_catalogue_state = PIXLITE_CATALOGUE_NO_CARD;
    media_worker(NULL);
    poll_media();
    label_is(media.status, "No microSD card. Showing cached media.");
    assert(!cue_ui->media_missing[1] && lv_obj_get_child_cnt(cue_ui->grid) == available_cues);
    assert(!media.ready && lv_obj_get_child_cnt(media.list) == 1);
    read_media(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    fixture_catalogue_state = PIXLITE_CATALOGUE_COMPLETE;
    fixture_empty_media = true;
    media_worker(NULL);
    poll_media();
    fixture_empty_media = false;
    assert(media.ready && media.cached && !media.pending_catalogue);
    assert_media_placeholder("No visible playlists");
    assert_media_layout();
    save_native_frame("native-empty-playlists");
    assert(cue_ui->media_missing[1] && lv_obj_get_child_cnt(cue_ui->grid) == available_cues - 1);
    assert(memcmp(&retained_binding, &cue_ui->profile.playback[0], sizeof(retained_binding)) == 0);
    assert(cue_ui->profile.pages[0].cues[1].visible);
    label_is(media.status, "No visible playlists");
    offer_file_playback("Evening", &cue_ui->profile.playback[0]);
    assert(!cue_playback.pending && !pending_verification && playback_calls == 3);
    label_is(media.status, "File unavailable. Refresh the controller catalogue.");
    fixture_catalogue_state = PIXLITE_CATALOGUE_NO_CARD;
    read_media(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(cue_ui->media_missing[1] && lv_obj_get_child_cnt(cue_ui->grid) == available_cues - 1);
    fixture_catalogue_state = PIXLITE_CATALOGUE_COMPLETE;
    read_media(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(!cue_ui->media_missing[1] && lv_obj_get_child_cnt(cue_ui->grid) == available_cues);
    assert(memcmp(&retained_binding, &cue_ui->profile.playback[0], sizeof(retained_binding)) == 0);
    touch(412,32,true); touch(412,32,false);
    assert(!media_is_open() && !media.cached && playback_calls == 3);
    fixture_many_media = true;
    for (size_t i = 1; i < PROFILE_MAX_CONTROLLERS; ++i) {
        cue_ui->profile.controllers[i] = cue_ui->profile.controllers[0];
        snprintf(cue_ui->profile.controllers[i].mac, sizeof(cue_ui->profile.controllers[i].mac), "02ABCDEF00%02X", (unsigned)i + 1);
        snprintf(cue_ui->profile.controllers[i].ip, sizeof(cue_ui->profile.controllers[i].ip), "192.0.2.%u", (unsigned)i + 44);
    }
    cue_ui->profile.controller_count = PROFILE_MAX_CONTROLLERS;
    cue_ui->profile.playback_count = 2;
    cue_ui->profile.playback[1] = (profile_cue_playback_t){.slot = 0, .mac = "02ABCDEF0002", .file = "Elsewhere.scn"};
    sync_navigation(); tap_widget(navigation.buttons[NAV_CONTROLS]);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(cue_ui->media_missing[1] && !cue_ui->media_missing[0] && playback_calls == 3);
    tap_widget(media.scenes);
    lv_refr_now(display);
    assert(lv_obj_get_child_cnt(media.list) == MEDIA_PAGE_SIZE);
    assert(!lv_obj_has_state(media.next, LV_STATE_DISABLED));
    lv_obj_t *long_row = lv_obj_get_child(media.list, 0);
    lv_obj_t *long_label = lv_obj_get_child(long_row, 0);
    lv_area_t long_bounds, label_bounds, next_bounds;
    lv_obj_get_coords(long_row, &long_bounds);
    lv_obj_get_coords(long_label, &label_bounds);
    lv_obj_get_coords(lv_obj_get_child(media.list, 1), &next_bounds);
    assert(lv_obj_get_height(long_label) > lv_font_montserrat_16.line_height);
    assert(label_bounds.y1 >= long_bounds.y1 && label_bounds.y2 <= long_bounds.y2 && long_bounds.y2 < next_bounds.y1);
    assert(lv_obj_get_height(long_row) == 48);
    lv_area_t final_row, list_bounds;
    lv_obj_get_coords(lv_obj_get_child(media.list, MEDIA_PAGE_SIZE - 1), &final_row);
    lv_obj_get_coords(media.list, &list_bounds);
    assert(final_row.y2 <= list_bounds.y2);
    save_native_frame("native-media-three-rows");
    assert(lv_obj_get_width(media.target) == 448);
    tap_widget(media.next);
    assert(media.page == 1 && lv_obj_get_child_cnt(media.list) == MEDIA_PAGE_SIZE);
    lv_refr_now(display);
    save_native_frame("native-media-next-page");
    touch(100,210,true); touch(100,210,false);
    const size_t selected_before_repeat = media.selected;
    assert(selected_before_repeat < media.catalogue.count);
    tap_widget(media_selected_action(false));
    lv_refr_now(display);
    assert(media.repeat_sheet && media.loop && !cue_playback.pending);
    save_native_frame("native-repeat-picker");
    touch(350,452,true); touch(350,452,false);
    assert(media.repeat_sheet && !cue_playback.pending);
    touch(412,32,true); touch(412,32,false);
    assert(!media.repeat_sheet && media.loop);
    tap_widget(media_selected_action(false));
    media.repeat_mac[0] = media.repeat_mac[0] == 'F' ? 'E' : 'F';
    lv_refr_now(display);
    touch(240,148,true); touch(240,148,false);
    assert(!media.repeat_sheet && media.loop && !media.once[selected_before_repeat] && !cue_playback.pending);
    tap_widget(media_selected_action(false));
    lv_refr_now(display);
    touch(240,148,true); touch(240,148,false);
    assert(!media.repeat_sheet && !media.loop && media.selected == selected_before_repeat && !cue_playback.pending);
    label_is(lv_obj_get_child(media.repeat, 0), "Repeat: Play once");
    assert(media.once[selected_before_repeat]);
    lv_obj_t *selected_row = lv_obj_get_parent(media_selected_action(false));
    lv_obj_t *other_row = lv_obj_get_child(media.list, 0);
    if (other_row == selected_row) other_row = lv_obj_get_child(media.list, 1);
    tap_widget(other_row); assert(media.loop && media.selected != selected_before_repeat);
    tap_widget(selected_row); assert(!media.loop && media.selected == selected_before_repeat);
    save_native_frame("native-media-row-repeat-once");
    tap_widget(media_selected_action(false));
    lv_refr_now(display);
    touch(240,216,true); touch(240,216,false);
    assert(!media.repeat_sheet && media.loop && playback_calls == 3);
    tap_widget(media.output);
    puts("Drawing power with the maximum native catalogue.");
    open_media_power(NULL);
    assert(media.power.sheet);
    refresh_media_power(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    lv_refr_now(display);
    assert(media.power.valid && lv_obj_get_child_cnt(media.power.readings) == 2);
    const uint64_t identify_capacity_now=(uint64_t)esp_timer_get_time()/1000;
    assert(panel_identify_offer(99,fixture_generation,identify_capacity_now));
    assert(panel_identify_commit(99,true,identify_capacity_now));identify_tick(NULL);
    assert(identify_surface);lv_refr_now(display);
    save_native_frame_now("native-identify-over-power");
    panel_identify_cancel();identify_tick(NULL);assert(!identify_surface&&media.power.sheet);
    touch(0,0,false);finish_motion();
    close_media_power(NULL);
    close_media_output(NULL);
    finish_motion();
    assert(media.selected == selected_before_repeat && lv_obj_get_child_cnt(media.list) == MEDIA_PAGE_SIZE);
    lv_mem_monitor_t memory;
    lv_mem_monitor(&memory);
    assert(memory.free_biggest_size >= 8192);
    printf("Native catalogue host heap: %u free bytes, largest block %u.\n",
        (unsigned)memory.free_size, (unsigned)memory.free_biggest_size);
    touch(412,32,true); touch(412,32,false);
    assert(!media_is_open() && playback_calls == 3);
    assert(lv_anim_get(media.list, surface_opacity) == NULL && lv_anim_get(media.surface, page_heading_opacity) == NULL);
    sync_devices_button();
    sync_navigation(); tap_widget(navigation.buttons[NAV_DEVICES]);
    finish_motion();
    assert(!lv_obj_has_flag(devices.surface, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_get_child_cnt(devices.list) == 4 && pending_verification == NULL);
    lv_event_send(lv_obj_get_child(devices.list, 0), LV_EVENT_SHORT_CLICKED, NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.ready && media.catalogue.count == PIXLITE_MAX_MEDIA);
    open_media_output(NULL);
    assert(media.output_sheet);
    save_native_frame("native-output-controls");
    assert_header_bounds(lv_obj_get_child(media.output_sheet, 1));
    open_media_power(NULL);
    assert(media.power.sheet);
    lv_mem_monitor_t devices_memory;
    lv_mem_monitor(&devices_memory);
    printf("Roster-to-power capacity before read: %u free, largest block %u.\n", (unsigned)devices_memory.free_size, (unsigned)devices_memory.free_biggest_size);
    fixture_large_power = true;
    refresh_media_power(NULL);
    assert(pending_verification == media_worker);
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.power.valid && media.power.snapshot.capability.ports == 16);
    lv_refr_now(display);
    close_media_power(NULL);
    close_media_output(NULL);
    close_media();
    fixture_large_power = false;
    assert(lv_obj_get_child_cnt(devices.list) == 4 && devices.page == 0);
    for (size_t i = 1; i < 4; ++i) {
        tap_widget(devices.next);
        assert(devices.page == i && pending_verification == NULL && playback_calls == 3);
    }
    assert(lv_obj_get_child_cnt(devices.list) == 4 && lv_obj_has_state(devices.next, LV_STATE_DISABLED));
    lv_refr_now(display);
    lv_obj_t *last_device = lv_obj_get_child(devices.list, 3);
    label_is(lv_obj_get_child(last_device, 1), "Unverified");
    fixture_discovered = (adar_roster_t){.count = 2};
    fixture_discovered.rows[0] = cue_ui->profile.controllers[0];
    strcpy(fixture_discovered.rows[0].ip, "192.0.2.201");
    fixture_discovered.rows[1] = (profile_controller_t){
        .mac = "021234567888", .ip = "192.0.2.99", .model = "Discovered PixLite"
    };
    lv_event_send(devices.refresh, LV_EVENT_SHORT_CLICKED, NULL);
    assert(devices.scanning && pending_verification == scan_device_roster);
    pending_verification = NULL;
    scan_device_roster(NULL);
    poll_device_scan();
    assert(!devices.scanning && fixture_scans == 1 && device_row_count() == 17);
    assert(devices.page == 3 && !lv_obj_has_state(devices.next, LV_STATE_DISABLED));
    lv_event_send(devices.next, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *discovered = lv_obj_get_child(devices.list, 0);
    label_is(lv_obj_get_child(discovered, 0), "Discovered PixLite");
    label_is(lv_obj_get_child(discovered, 1), "Not added (192.0.2.99)");
    assert(!lv_obj_has_flag(discovered, LV_OBJ_FLAG_CLICKABLE));
    assert(cue_ui->profile.controller_count == 16 && playback_calls == 3);

    fixture_scan_result = ESP_FAIL;
    lv_event_send(devices.refresh, LV_EVENT_SHORT_CLICKED, NULL);
    assert(pending_verification == scan_device_roster);
    pending_verification = NULL;
    scan_device_roster(NULL);
    poll_device_scan();
    assert(device_row_count() == 17 && fixture_scans == 2);
    fixture_scan_result = ESP_OK;
    fixture_discovered.count = 0;
    lv_event_send(devices.refresh, LV_EVENT_SHORT_CLICKED, NULL);
    pending_verification = NULL;
    scan_device_roster(NULL);
    poll_device_scan();
    assert(device_row_count() == 16 && devices.page == 3);
    last_device = lv_obj_get_child(devices.list, 3);
    tap_widget(last_device);
    assert(media_is_open() && pending_verification == media_worker && playback_calls == 3);
    fixture_catalogue_mac = "02ABCDEF0010";
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    assert(media.ready && lv_dropdown_get_selected(media.target) == 15 && playback_calls == 3);
    lv_dropdown_set_selected(media.target, 0);
    lv_event_send(media.target, LV_EVENT_VALUE_CHANGED, NULL);
    assert(pending_verification == media_worker && !media.cached && !media.ready);
    assert_media_placeholder("Unverified");
    fixture_catalogue_mac = "02ABCDEF0001";
    fixture_catalogue_state = PIXLITE_CATALOGUE_BUSY;
    pending_verification = NULL;
    media_worker(NULL);
    poll_media();
    fixture_catalogue_state = PIXLITE_CATALOGUE_COMPLETE;
    assert(!media.cached && !media.ready && playback_calls == 3);
    assert_media_placeholder("Unverified");
    assert_media_layout();
    save_native_frame("native-catalogue-incomplete");
    touch(412,32,true); touch(412,32,false);
    assert(!media_is_open() && devices.page == 3 && !lv_obj_has_flag(devices.surface, LV_OBJ_FLAG_HIDDEN));
    fixture_playback_enabled = false;
    lv_tick_inc(60000); check_idle(NULL); finish_motion();
    assert(!lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(devices.surface, LV_OBJ_FLAG_HIDDEN));
    assert(backlight == 57);
    lv_tick_inc(300000); check_idle(NULL);
    assert(backlight == 0);
    fixture_wake = false;
    fixture_revision++;
    update_profile(NULL);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN) && backlight == 57);
    lv_tick_inc(900000); check_idle(NULL);
    assert(lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    tap_more_or_back();
    touch(230,118,true); touch(230,118,false);
    assert(!lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN));
    finish_motion();
    lv_tick_inc(WAKE_DIM_AFTER_MS - lv_tick_elaps(wake_started_at)); check_idle(NULL);
    assert(lv_anim_get(wake_screen, apply_backlight) != NULL);
    lv_tick_inc(100); lv_anim_refr_now();
    assert(backlight > 10 && backlight < 57);
    touch(110,145,true);
    assert(backlight == 57 && lv_anim_get(wake_screen, apply_backlight) == NULL);
    finish_motion(); touch(110,145,false);
    assert(!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    fixture_operator = (profile_operator_policy_t){.generation = 2, .enabled = true, .auto_lock_seconds = 30};
    check_idle(NULL);
    assert(operator_locked && !lv_obj_has_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN));
    assert(admin.generation == 0 && !lv_obj_has_flag(more.lock, LV_OBJ_FLAG_HIDDEN));
    enter_operator_fixture();
    void (*unlock_worker)(void *) = pending_verification;
    pending_verification = NULL;
    unlock_worker(NULL);
    ++fixture_operator.generation;
    check_idle(NULL);
    assert(operator_locked);
    enter_operator_fixture();
    pending_verification = NULL;
    touch(315,145,true);
    unlock_worker(NULL);
    check_idle(NULL);
    touch(315,145,false);
    assert(!operator_locked && playback_calls == 3 && admin.generation == 0);
    touch(350,118,true); touch(350,118,false);
    assert(operator_locked);
    enter_operator_fixture();
    pending_verification = NULL;
    unlock_worker(NULL);
    check_idle(NULL);
    assert(!operator_locked);
    tap_more_or_back();
    lv_disp_trig_activity(display);
    lv_tick_inc(29999);
    check_idle(NULL);
    assert(!operator_locked);
    lv_tick_inc(1);
    check_idle(NULL);
    assert(operator_locked);
    fixture_controllers = 0;
    fixture_revision++;
    update_profile(NULL);
    lv_refr_now(display);
    touch(110,145,true); touch(110,145,false);
    assert(!lv_obj_has_flag(setup.surface, LV_OBJ_FLAG_HIDDEN));
    assert(lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN));
    assert(!lv_obj_has_flag(ethernet_label, LV_OBJ_FLAG_HIDDEN));
    assert(!operator_locked && lv_obj_has_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN));
    label_is(cue_ui->status, "Cue playback is unavailable");
    puts("LVGL setup, More, operator lock, swipe, wake, catalogue and confirmed playback fixtures passed.");
}
