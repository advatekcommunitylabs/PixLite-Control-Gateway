#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "adar_responder.h"
#include "adar_control.h"
#include "board_ethernet_ch390.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl_rt_tuning.h"
#include "mbedtls/platform_util.h"
#include "ota_boot.h"
#include "panel_profile.h"
#include "panel_factory_reset.h"
#include "panel_logo.h"
#ifdef ESP_PLATFORM
#include "panel_screensaver.h"
extern const uint8_t labs_screensaver_pixels[] asm("_binary_labs_screensaver_rgb565_start");
#endif
#include "panel_identify.h"
#include "panel_services.h"
#include "panel_services_ui.h"
#include "panel_accent.h"
#include "panel_display_name.h"
#include "panel_readback.h"
#include "panel_read_failure.h"
#include "panel_caption.h"
#include "panel_spacing.h"
#include "panel_memory.h"
#include "panel_network_eth.h"
#include "panel_network_store.h"
#include "panel_network_web.h"
#include "panel_observer.h"
#ifdef ESP_PLATFORM
#include "panel_osc.h"
#endif
#include "pixlite_cues.h"
#include "adar_discovery.h"
#include "panel_colour_ui.h"
#include "pixlite_verify.h"
#include "profile_auth.h"
#include "profile_identity.h"
#include "sdkconfig.h"
#include "web_preview.h"
#include "withthewind_board_lvgl_init.h"

#include "panel_art.h"
#include "panel_i18n.h"
#include "panel_keyboard.h"
#include "panel_ipv4_ui.h"
#define lv_label_set_text_static panel_label_static
#define lv_label_set_text panel_label_content
#define lv_label_set_text_fmt panel_label_format
#define lv_dropdown_set_options_static panel_dropdown_static


#if defined(CONFIG_BT_ENABLED) || \
    defined(CONFIG_APP_FEATURE_BLE) || defined(CONFIG_APP_FEATURE_MESH) || \
    defined(CONFIG_APP_FEATURE_MQTT) || defined(CONFIG_APP_ENABLE_RS485) || \
    defined(CONFIG_BOARD_BEEP_VIA_IO_EXPANDER) || !defined(CONFIG_BOARD_ETH_CH390_ENABLE)
#error "Firmware requires wired Ethernet with Bluetooth, MQTT, RS485 and buzzer disabled"
#endif
#ifdef ADVATEK_WIFI_BENCH
void panel_wifi_bench_start(void);
#endif

#ifdef ADVATEK_ADAR_FAMILY
_Static_assert(ADVATEK_ADAR_FAMILY > 0 && ADVATEK_ADAR_FAMILY < ADAR_WILDCARD &&
               ADVATEK_ADAR_FAMILY != ADAR_PIXLITE_MK3_FAMILY, "Use an allocated panel ADAR family");
_Static_assert(ADVATEK_ADAR_OEM < ADAR_WILDCARD, "Use an allocated ADAR OEM");
_Static_assert(ADVATEK_ADAR_FW_CHECK_BIT <= UINT8_MAX, "ADAR firmware check bit must fit in one byte");
#endif

static uint32_t interface_accent = PANEL_ORANGE;
static void apply_interface_accent(uint32_t accent);
static const char *TAG = "advatek_panel";
static esp_err_t ethernet_start_result;
static esp_err_t web_start_result;
static lv_timer_t *code_timer;
static lv_obj_t *code_label;
static lv_obj_t *operator_surface;
static lv_obj_t *ethernet_label;
static bool waking;
static uint32_t wake_started_at;
static bool first_frame_drawn;
static int applied_backlight = -1;
static int target_backlight = -1;
static bool touch_present;
static lv_obj_t *identify_surface;
static uint32_t identify_elapsed;
static uint32_t identify_frame;
static char identify_name[33];
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
enum { FIRST_FRAME_WAITING, FIRST_FRAME_READY, FIRST_FRAME_FAILED, FIRST_FRAME_TIMEOUT_US = 5000000 };
static atomic_uint first_frame_state;
#endif
static struct {
    lv_obj_t *surface;
    lv_obj_t *connect;
    lv_obj_t *address;
    lv_obj_t *message;
    char network[40];
    lv_obj_t *settings, *discover;
} setup;

static struct {
    lv_obj_t *surface;
    lv_obj_t *address;
    lv_obj_t *access_surface;
    lv_obj_t *access_address;
    lv_obj_t *access_network;
    lv_obj_t *reveal;
    lv_obj_t *code;
    lv_obj_t *sleep;
    lv_obj_t *lock;
    lv_obj_t *last;
    lv_obj_t *result_surface;
    lv_obj_t *result_detail;
    lv_obj_t *result_next;
    unsigned result_page;
} more;

static void clear_web_code(void);
static lv_obj_t *menu_button(lv_obj_t *parent, const char *text, lv_coord_t width, lv_coord_t height);
static void close_web_access(void);
static void sync_navigation(void);
static void hide_navigation(void);
static void sync_operator_lock(void);
static void clear_operator_entry(void);
static profile_operator_policy_t operator_policy;
static bool operator_locked, operator_configured;

static bool operator_can_act(void)
{
    return !operator_locked && profile_operator_policy().generation == operator_policy.generation;
}

static struct {
    size_t index;
    panel_profile_t profile;
    lv_obj_t *name;
    lv_obj_t *previous;
    lv_obj_t *next;
    lv_obj_t *grid;
    lv_obj_t *dots;
    lv_obj_t *status, *lights_status, *lights_missing;
    lv_obj_t *selected;
    lv_obj_t *buttons[PROFILE_MAX_CUES], *targets[PROFILE_MAX_CUES];
    int connection_phase[PROFILE_MAX_CUES];
    uint64_t playing_slots;
    bool media_missing[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    bool media_hidden[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    uint16_t group_missing[PROFILE_MAX_PAGES * PROFILE_MAX_CUES];
    struct {
        unsigned count, review;
        uint16_t blocked;
        char name[PROFILE_LABEL_BYTES];
        panel_group_member_t members[PROFILE_MAX_CONTROLLERS];
        pixlite_colour_selection_t colours[PROFILE_MAX_CONTROLLERS];
    } group;
    unsigned media_generation;
    struct {
        lv_point_t origin;
        uint32_t started;
        int32_t dx;
        int32_t dy;
        int32_t offset;
        bool tracking;
        bool moved;
    } swipe;
} *cue_ui;

/* Called only on the display task; rotating buffers support multi-name labels. */
static const char *display_controller(const profile_controller_t *controller)
{
    static char names[4][96];
    static unsigned next;
    char *name = names[next++ % 4];
    panel_display_name(cue_ui ? cue_ui->profile.controllers : NULL,
        cue_ui ? cue_ui->profile.controller_count : 0, controller, name, sizeof(names[0]));
    return name;
}

static struct {
    panel_observer_t state;
    uint32_t revision;
    unsigned generation, credential_epoch;
    atomic_uint epoch;
    bool running, paused, link_down;
    atomic_bool done;
    struct {
        profile_controller_t controller;
        size_t target;
        uint32_t revision;
        unsigned generation, epoch;
        int64_t deadline;
        bool catalogue;
    } job;
    pixlite_verify_result_t result;
    pixlite_status_t status;
    pixlite_native_catalogue_t *catalogue;
    int64_t finished_at;
    struct {
        pixlite_status_t status;
        int64_t read_at;
    } playback[PROFILE_MAX_CONTROLLERS];
} observer;

static panel_observer_snapshot_t observer_snapshot;
static portMUX_TYPE observer_snapshot_lock = portMUX_INITIALIZER_UNLOCKED;

bool panel_read_observations(uint32_t revision, unsigned generation, panel_observer_snapshot_t *snapshot)
{
    portENTER_CRITICAL(&observer_snapshot_lock);
    const bool current = observer_snapshot.revision == revision && observer_snapshot.generation == generation;
    if (current) *snapshot = observer_snapshot;
    portEXIT_CRITICAL(&observer_snapshot_lock);
    // A stalled UI must not keep publishing its last playback indication.
    if (current && esp_timer_get_time() - snapshot->published_at > 5000000) snapshot->playing_slots = 0;
    if (!current) return false;
    const int64_t now = esp_timer_get_time();
    return now >= snapshot->published_at && now - snapshot->published_at <= 2000000;
}

typedef struct { unsigned output, percent; } intensity_selection_t;

static const char *const intensity_outputs[PIXLITE_INTENSITY_OUTPUTS] = {"Pixels", "Aux 1", "Aux 2", "Aux 3", "Aux 4", "Aux 5", "Aux 6", "Aux 7", "Aux 8"};

enum { CUE_CONFIRM_US = 30000000, CUE_PLAYBACK_STACK_BYTES = 12288 };
static struct {
    lv_obj_t *surface;
    lv_obj_t *detail;
    lv_obj_t *confirm;
    lv_obj_t *review;
    char confirmation_text[384];
    profile_controller_t controller;
    profile_cue_playback_t binding;
    pixlite_action_t action;
    intensity_selection_t intensity;
    pixlite_colour_selection_t colour;
    uint32_t revision;
    unsigned generation, demo_state;
    int64_t deadline;
    bool pending;
    bool running;
    bool confirm_armed;
    lv_point_t confirm_origin;
    atomic_bool done, intensity_revoked;
    pixlite_play_result_t result;
} cue_playback;

static panel_last_action_t last_action;
static portMUX_TYPE last_action_lock = portMUX_INITIALIZER_UNLOCKED;

bool panel_read_last_action(uint32_t revision, unsigned generation, panel_last_action_t *snapshot)
{
    portENTER_CRITICAL(&last_action_lock);
    const bool current = last_action.message && last_action.revision == revision && last_action.generation == generation;
    if (current) *snapshot = last_action;
    portEXIT_CRITICAL(&last_action_lock);
    return current;
}

static void hide_last_action(void)
{
    if (more.result_next) {lv_obj_del(more.result_next); more.result_next=NULL;}
    if (more.result_surface) lv_obj_add_flag(more.result_surface,LV_OBJ_FLAG_HIDDEN);
    sync_navigation();
}

static void sync_last_action(void)
{
    if (last_action.message && (last_action.revision != panel_profile_revision() ||
        last_action.generation != profile_auth_generation())) {
        portENTER_CRITICAL(&last_action_lock);
        last_action.message = NULL;
        portEXIT_CRITICAL(&last_action_lock);
    }
    if (last_action.message) lv_obj_clear_flag(more.last, LV_OBJ_FLAG_HIDDEN);
    else {
        lv_obj_add_flag(more.last, LV_OBJ_FLAG_HIDDEN);
        hide_last_action();
    }
}

static void next_group_result(lv_event_t *event);

static void show_last_action(lv_event_t *event)
{
    (void)event;
    sync_last_action();
    if (!last_action.message || !operator_can_act()) return;
    clear_web_code();
    if (last_action.group_count) {
        if (more.result_page >= last_action.group_count) more.result_page = 0;
        const panel_group_member_t *member = &last_action.members[more.result_page];
        char title[PIXLITE_MEDIA_NAME_BYTES];
        panel_member_title(member, title);
        lv_label_set_text_fmt(more.result_detail, "%s\nMember %u of %u\n\n%s\n%s\n%s\n%s", last_action.group_name,
            more.result_page + 1, last_action.group_count, display_controller(&member->controller),
            panel_member_action(member), title, panel_group_result_label(member->result));
        if (!more.result_next) {
            more.result_next = menu_button(more.result_surface,"Next member",160,44);
            lv_obj_align(more.result_next,LV_ALIGN_BOTTOM_RIGHT,-16,-16);
            lv_obj_add_event_cb(more.result_next,next_group_result,LV_EVENT_SHORT_CLICKED,NULL);
        }
        lv_obj_clear_flag(more.result_next, LV_OBJ_FLAG_HIDDEN);
        hide_navigation();
    lv_obj_clear_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (more.result_next) {lv_obj_del(more.result_next); more.result_next=NULL;}
    const bool file = last_action.action == PIXLITE_ACTION_FILE;
    lv_label_set_text_fmt(more.result_detail, "%s\n\n%s\n%s%s%s", last_action.message, panel_last_action_label(&last_action),
        display_controller(&last_action.controller), file ? "\n" : "", file ? last_action.binding.file : "");
    hide_navigation();
    lv_obj_clear_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN);
}

static void next_group_result(lv_event_t *event)
{
    (void)event;
    if (!last_action.group_count) return;
    more.result_page = (more.result_page + 1) % last_action.group_count;
    show_last_action(NULL);
}

static void offer_file_playback(const char *label, const profile_cue_playback_t *binding);
static void cancel_cue_confirmation(void);
static void run_touch_binding(const char *label, const profile_cue_playback_t *binding);
static void close_media(void);
static void close_devices(void);
static void restore_devices(void);
static void sync_devices_button(void);
static lv_obj_t *colour_button;
static void sync_navigation(void);
static void hide_navigation(void);
static char operator_target[13];
static bool colour_hides_cues;
static void colour_navigation(void);
static void release_cue_widgets(void);
static void poll_media(void);
static void poll_controllers(void);
static void update_cue_connections(void);
static void update_lights_status(void);
static void update_device_connections(void);
static bool devices_scanning(void);
static void invalidate_media_mode(void);
static void invalidate_media_intensity(void);
static void playback_status(const char *message);

static const char *idle_cue_status(void)
{
    if (!touch_present) return "Touch driver unavailable";
    if (panel_demo_enabled()) return "Demo mode. No output commands.";
    return pixlite_playback_enabled() ? "Select a cue" : "Cue playback is unavailable";
}

static lv_style_t playing_border;
static lv_style_t panel_button_base, panel_button_pressed, panel_button_disabled, panel_button_primary, panel_primary_pressed;

static void primary_pressed_palette(uint32_t accent)
{
    const lv_color_t pressed = lv_color_mix(lv_color_hex(accent), lv_color_black(), LV_OPA_80);
    lv_style_set_bg_color(&panel_primary_pressed, pressed);
    lv_style_set_text_color(&panel_primary_pressed, lv_color_hex(panel_accent_ink(lv_color_to32(pressed) & 0xFFFFFF)));
}

static lv_obj_t *panel_button(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    static bool ready;
    if (!ready) {
        lv_style_init(&panel_button_base);
        lv_style_set_radius(&panel_button_base, 10);
        lv_style_set_text_font(&panel_button_base, panel_font(16));
        lv_style_set_text_color(&panel_button_base, lv_color_hex(PANEL_TEXT));
        lv_style_set_bg_color(&panel_button_base, lv_color_hex(PANEL_SURFACE));
        lv_style_set_bg_opa(&panel_button_base, LV_OPA_COVER);
        lv_style_set_border_width(&panel_button_base, 1);
        lv_style_set_border_color(&panel_button_base, lv_color_mix(lv_color_hex(PANEL_LINE), lv_color_hex(PANEL_BACKGROUND), LV_OPA_50));
        // Share the inset adjustment across tiles. LVGL counts the border
        // as padding, so the extra two pixels must not shift the text.
        lv_style_init(&playing_border);
        lv_style_set_border_width(&playing_border, 3);
        lv_style_set_pad_all(&playing_border, -2);
        lv_style_init(&panel_button_pressed);
        lv_style_set_bg_color(&panel_button_pressed, lv_color_mix(lv_color_white(), lv_color_hex(PANEL_SURFACE), LV_OPA_20));
        lv_style_set_border_width(&panel_button_pressed, 2);
        lv_style_set_border_color(&panel_button_pressed, lv_color_hex(interface_accent));
        lv_style_init(&panel_button_disabled);
        lv_style_set_bg_color(&panel_button_disabled, lv_color_mix(lv_color_hex(PANEL_SURFACE), lv_color_hex(PANEL_BACKGROUND), LV_OPA_60));
        lv_style_set_text_color(&panel_button_disabled, lv_color_hex(PANEL_MUTED));
        lv_style_set_border_color(&panel_button_disabled, lv_color_mix(lv_color_hex(PANEL_LINE), lv_color_hex(PANEL_BACKGROUND), LV_OPA_50));
        lv_style_init(&panel_button_primary);
        lv_style_set_bg_color(&panel_button_primary, lv_color_hex(interface_accent));
        lv_style_set_border_color(&panel_button_primary, lv_color_hex(interface_accent));
        lv_style_set_text_color(&panel_button_primary, lv_color_hex(panel_accent_ink(interface_accent)));
        lv_style_init(&panel_primary_pressed);
        primary_pressed_palette(interface_accent);
        ready = true;
    }
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, width, height);
    lv_obj_add_style(button, &panel_button_base, 0);
    lv_obj_add_style(button, &panel_button_pressed, LV_STATE_PRESSED);
    lv_obj_add_style(button, &panel_button_disabled, LV_STATE_DISABLED);
    return button;
}

static void panel_primary(lv_obj_t *button)
{
    /* State-specific disabled styling takes precedence over this shared role. */
    lv_obj_add_style(button, &panel_button_primary, 0);
    lv_obj_add_style(button, &panel_primary_pressed, LV_STATE_PRESSED);
}

static lv_style_t dropdown_surface, dropdown_selected, field_focused, keyboard_key, accent_cursor;

static void apply_panel_control_theme(lv_theme_t *theme, lv_obj_t *object)
{
    (void)theme;
    if (lv_obj_check_type(object, &lv_dropdown_class)) {
        lv_obj_add_style(object, &dropdown_surface, LV_PART_MAIN);
    } else if (lv_obj_check_type(object, &lv_dropdownlist_class)) {
        lv_obj_add_style(object, &dropdown_surface, LV_PART_MAIN);
        lv_obj_add_style(object, &dropdown_selected, LV_PART_SELECTED | LV_STATE_CHECKED);
        lv_obj_add_style(object, &dropdown_selected, LV_PART_SELECTED | LV_STATE_PRESSED);
    } else if (lv_obj_check_type(object, &lv_textarea_class)) {
        lv_obj_add_style(object, &dropdown_surface, LV_PART_MAIN);
        lv_obj_set_style_text_align(object,LV_TEXT_ALIGN_LEFT,LV_PART_MAIN);
        lv_obj_set_style_pad_left(object,12,LV_PART_MAIN);lv_obj_set_style_pad_right(object,12,LV_PART_MAIN);
        lv_obj_add_style(object, &field_focused, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_add_style(object, &accent_cursor, LV_PART_CURSOR);
    } else if (lv_obj_check_type(object, &lv_keyboard_class)) {
        lv_obj_set_style_bg_color(object, lv_color_hex(PANEL_BACKGROUND), LV_PART_MAIN);
        lv_obj_add_style(object, &keyboard_key, LV_PART_ITEMS);
        lv_obj_add_style(object, &dropdown_selected, LV_PART_ITEMS | LV_STATE_PRESSED);
        /* LVGL marks ordinary keyboard control keys as checked. Keep them neutral. */
        lv_obj_add_style(object, &keyboard_key, LV_PART_ITEMS | LV_STATE_CHECKED);
    }
}

static void set_panel_theme(lv_disp_t *display)
{
    static lv_theme_t theme;
    static bool styles_ready;
    lv_theme_t *base = lv_theme_default_init(display, lv_color_hex(interface_accent),
        lv_color_hex(PANEL_MUTED), true, panel_font(16));
    if (!styles_ready) {
        lv_style_init(&dropdown_surface);
        lv_style_set_bg_color(&dropdown_surface, lv_color_hex(PANEL_SURFACE));
        lv_style_set_bg_opa(&dropdown_surface, LV_OPA_COVER);
        lv_style_set_text_color(&dropdown_surface, lv_color_hex(PANEL_TEXT));
        lv_style_set_radius(&dropdown_surface, 10);
        lv_style_set_text_font(&dropdown_surface, panel_font(16));
        lv_style_set_border_color(&dropdown_surface, lv_color_hex(PANEL_LINE));
        lv_style_init(&accent_cursor);
        lv_style_set_bg_color(&accent_cursor,lv_color_hex(interface_accent));
        lv_style_init(&field_focused);
        lv_style_set_border_color(&field_focused, lv_color_hex(interface_accent));
        lv_style_init(&keyboard_key);
        lv_style_set_bg_color(&keyboard_key, lv_color_hex(PANEL_SURFACE));
        lv_style_set_bg_opa(&keyboard_key, LV_OPA_COVER);
        lv_style_set_text_color(&keyboard_key, lv_color_hex(PANEL_TEXT));
        lv_style_set_text_font(&keyboard_key, panel_font(16));
        lv_style_set_radius(&keyboard_key, 8);
        lv_style_set_border_width(&keyboard_key, 0);
        lv_style_init(&dropdown_selected);
        lv_style_set_bg_color(&dropdown_selected, lv_color_hex(interface_accent));
        lv_style_set_bg_opa(&dropdown_selected, LV_OPA_COVER);
        lv_style_set_text_color(&dropdown_selected, lv_color_hex(panel_accent_ink(interface_accent)));
        styles_ready = true;
    }
    theme = *base;
    lv_theme_set_parent(&theme, base);
    lv_theme_set_apply_cb(&theme, apply_panel_control_theme);
    lv_disp_set_theme(display, &theme);
}

static lv_obj_t *panel_image(lv_obj_t *parent, const lv_img_dsc_t *asset, uint32_t colour)
{
    lv_obj_t *image = lv_img_create(parent);
    lv_img_set_src(image, asset);
    lv_obj_set_style_img_recolor(image, lv_color_hex(colour), 0);
    lv_obj_set_style_img_recolor_opa(image, LV_OPA_COVER, 0);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_CLICKABLE);
    return image;
}

static struct {
    lv_obj_t *image;
    lv_img_dsc_t descriptor;
    uint8_t *pixels;
    uint32_t revision;
    bool loaded;
} cue_logo;

static void refresh_cue_logo(void)
{
    uint32_t revision;
    if (!cue_logo.image || panel_logo_version(&revision) != ESP_OK ||
        (cue_logo.loaded && cue_logo.revision == revision)) return;
    if (!revision) {cue_logo.loaded = true; return;}
    uint8_t *record = panel_memory_allocate(PANEL_LOGO_BYTES);
    if (!record) return;
    size_t size = PANEL_LOGO_BYTES;
    if (panel_logo_read(record, &size) != ESP_OK) {free(record);return;}
    const unsigned width = panel_logo_width(record), height = panel_logo_height(record);
    if (width && !cue_logo.pixels) cue_logo.pixels = panel_memory_allocate(PANEL_LOGO_PIXELS);
    if (width && !cue_logo.pixels) {free(record);return;}
    lv_img_cache_invalidate_src(&cue_logo.descriptor);
    if (width && panel_logo_decode(record, size, cue_logo.pixels, PANEL_LOGO_PIXELS)) {
        cue_logo.descriptor = (lv_img_dsc_t){.header = {.cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = width, .h = height},
            .data_size = width * height * 3, .data = cue_logo.pixels};
        lv_img_set_src(cue_logo.image, &cue_logo.descriptor);
        const unsigned horizontal = art_advatek_logo.header.w * 256u / width;
        const unsigned vertical = art_advatek_logo.header.h * 256u / height;
        lv_img_set_zoom(cue_logo.image, horizontal < vertical ? horizontal : vertical);
        lv_obj_set_style_img_recolor_opa(cue_logo.image, LV_OPA_TRANSP, 0);
    } else {
        lv_img_set_src(cue_logo.image, &art_advatek_logo);
        lv_img_set_zoom(cue_logo.image, 256);
        lv_obj_set_style_img_recolor_opa(cue_logo.image, LV_OPA_COVER, 0);
        free(cue_logo.pixels);cue_logo.pixels = NULL;
    }
    lv_obj_set_pos(cue_logo.image, 16 + ((int)art_advatek_logo.header.w - (int)lv_obj_get_width(cue_logo.image)) / 2,
        15 + ((int)art_advatek_logo.header.h - (int)lv_obj_get_height(cue_logo.image)) / 2);
    cue_logo.revision = panel_logo_record_revision(record);cue_logo.loaded = true;
    free(record);
}

static void draw_cue_logo(lv_obj_t *parent)
{
    cue_logo.image = panel_image(parent, &art_advatek_logo, PANEL_TEXT);
    lv_obj_set_pos(cue_logo.image, 16, 15);
    refresh_cue_logo();
}

static const lv_img_dsc_t *cue_icon(const char *name)
{
    if (strcmp(name, "play") == 0) return &art_play;
    if (strcmp(name, "list") == 0) return &art_list;
    if (strcmp(name, "stop") == 0) return &art_stop;
    if (strcmp(name, "arrow-right") == 0) return &art_arrow_right;
    if (strcmp(name, "th-large") == 0) return &art_th_large;
    if (strcmp(name, "server") == 0) return &art_server;
    if (strcmp(name, "sliders-h") == 0) return &art_sliders_h;
    if (strcmp(name, "cog") == 0) return &art_cog;
    return NULL;
}

enum {
    CUE_ENTER_MS = 220, CUE_ENTER_PX = 26, CUE_FEEDBACK_MS = 160,
    SWIPE_SLOP_PX = 12, SWIPE_COMMIT_PX = 48, SWIPE_DRAG_MAX = 48,
    SWIPE_LIMIT_MS = 1000, SWIPE_RETURN_MS = 140
};

static void cue_page_motion(void *object, int32_t offset)
{
    const int32_t distance = offset < 0 ? -offset : offset;
    lv_obj_set_style_translate_x(object, offset, 0);
    lv_obj_set_style_opa(object, LV_OPA_COVER - distance, 0);
}

static void surface_opacity(void *object, int32_t opacity)
{
    lv_obj_set_style_opa(object, opacity, 0);
}

static void animate_surface(lv_obj_t *object, lv_anim_exec_xcb_t draw, int32_t from, int32_t to,
                            uint32_t duration, lv_anim_ready_cb_t ready)
{
    lv_anim_t motion;
    lv_anim_init(&motion);
    lv_anim_set_var(&motion, object);
    lv_anim_set_exec_cb(&motion, draw);
    lv_anim_set_values(&motion, from, to);
    lv_anim_set_time(&motion, duration);
    lv_anim_set_path_cb(&motion, lv_anim_path_ease_out);
    lv_anim_set_ready_cb(&motion, ready);
    if (lv_anim_start(&motion) == NULL) {
        draw(object, to);
        if (ready != NULL) ready(&motion);
    }
}

/* Keep the page background opaque. Fading its parent would expose the
 * persistent Cues page, including its logo, through the incoming page. */
static void page_heading_opacity(void *object, int32_t opacity)
{
    lv_obj_t *heading = lv_obj_get_child(object, 0);
    if (heading && lv_obj_check_type(heading, &lv_label_class))
        lv_obj_set_style_text_opa(heading, opacity, 0);
}

static void enter_page(lv_obj_t *surface)
{
    lv_anim_del(surface, surface_opacity);
    lv_anim_del(surface, page_heading_opacity);
    lv_obj_set_style_opa(surface, LV_OPA_COVER, 0);
    animate_surface(surface, page_heading_opacity, LV_OPA_60, LV_OPA_COVER, CUE_ENTER_MS, NULL);
}

static void cue_clicked(lv_event_t *event)
{
    if (!operator_can_act()) return;
    if (cue_ui->swipe.moved && lv_event_get_indev(event) != NULL) return;
    lv_obj_t *button = lv_event_get_target(event);
    const profile_cue_t *cue = lv_event_get_user_data(event);
    const size_t slot = cue - cue_ui->profile.pages[cue_ui->index].cues;
    if (cue_ui->media_generation == profile_auth_generation() &&
        cue_ui->media_missing[cue_ui->index * PROFILE_MAX_CUES + slot]) return;
    const profile_cue_playback_t *binding = panel_profile_cue_playback(&cue_ui->profile, cue_ui->index, slot);
    if (panel_demo_enabled()) {
        if (waking || lv_indev_get_type(lv_event_get_indev(event)) != LV_INDEV_TYPE_POINTER) return;
        if (cue_ui->selected) lv_obj_clear_state(cue_ui->selected, LV_STATE_CHECKED);
        lv_obj_add_state(button, LV_STATE_CHECKED);
        cue_ui->selected = button;
        lv_label_set_text_fmt(cue_ui->status, "Demo: %s", cue->label);
        animate_surface(cue_ui->status, surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_FEEDBACK_MS, NULL);
        return;
    }
    if (binding != NULL) {
        if (lv_indev_get_type(lv_event_get_indev(event)) == LV_INDEV_TYPE_POINTER && !waking) {
            run_touch_binding(cue->label, binding);
        }
        return;
    }
    lv_label_set_text_fmt(cue_ui->status, "No controller assigned: %s", cue->label);
    animate_surface(cue_ui->status, surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_FEEDBACK_MS, NULL);
}

static void page_clicked(lv_event_t *event);

static bool is_lights_page(const profile_page_t *page)
{
    return page->cue_count == 2 && strncmp(page->id, "switch-", 7) == 0;
}

static void render_cue_page(void)
{
    if (colour_hides_cues) return;
    const size_t page_count = cue_ui->profile.page_count;
    const profile_page_t *labels = &cue_ui->profile.pages[cue_ui->index];
    const lv_coord_t grid_width = page_count > 1 ? 400 : 448;
    const lv_coord_t gap = page_count > 1 ? 10 : 12;
    const bool light_switch = is_lights_page(labels);
    const size_t columns = light_switch ? 1 : 2;
    const lv_coord_t width = light_switch ? grid_width : (grid_width - gap) / 2;
    const lv_coord_t height = light_switch ? 100 : 76;
    lv_label_set_text(cue_ui->name, labels->name);
    cue_ui->swipe.tracking = false;
    lv_anim_del(cue_ui->grid, cue_page_motion);
    cue_page_motion(cue_ui->grid, 0);
    cue_ui->selected = NULL;
    memset(cue_ui->buttons, 0, sizeof(cue_ui->buttons));
    memset(cue_ui->targets, 0, sizeof(cue_ui->targets));
    memset(cue_ui->connection_phase, -1, sizeof(cue_ui->connection_phase));
    lv_obj_clean(cue_ui->grid);
    lv_obj_set_width(cue_ui->grid, grid_width);
    lv_obj_align(cue_ui->grid, LV_ALIGN_TOP_MID, 0, 110);
    size_t shown = 0;
    for (size_t index = 0; index < labels->cue_count; ++index) {
        const profile_cue_t *cue = &labels->cues[index];
        const profile_cue_playback_t *binding = panel_profile_cue_playback(&cue_ui->profile, cue_ui->index, index);
        const cue_tile_t *tile = panel_profile_find_cue(cue->id);
        const profile_cue_visual_t *visual = &cue_ui->profile.visuals[cue_ui->index * PROFILE_MAX_CUES + index];
        if (!cue->visible || !panel_profile_group_files_complete(&cue_ui->profile,cue_ui->index * PROFILE_MAX_CUES + index) || (tile == NULL && binding == NULL) ||
            (cue_ui->media_generation == profile_auth_generation() &&
                cue_ui->media_missing[cue_ui->index * PROFILE_MAX_CUES + index])) continue;
        lv_obj_t *button = panel_button(cue_ui->grid, width, height);
        lv_obj_set_style_bg_color(button, lv_color_mix(lv_color_hex(PANEL_SURFACE), lv_color_hex(PANEL_BACKGROUND), LV_OPA_40), 0);
        /* Highlight controller playback or demo selection, never the start of a swipe. */
        lv_obj_remove_style(button, &panel_button_pressed, LV_STATE_PRESSED);
        cue_ui->buttons[index] = button;
        lv_obj_add_flag(button, LV_OBJ_FLAG_EVENT_BUBBLE | LV_OBJ_FLAG_PRESS_LOCK);
        const size_t position = light_switch ? index : shown;
        lv_obj_align(button, LV_ALIGN_TOP_LEFT, (position % columns) * (width + gap), (position / columns) * (height + 10));
        lv_obj_set_style_border_color(button, lv_color_hex(visual->fixed ? visual->accent : interface_accent), LV_STATE_CHECKED);
        lv_obj_add_style(button, &playing_border, LV_STATE_CHECKED);
        lv_obj_add_event_cb(button, cue_clicked, LV_EVENT_CLICKED, (void *)cue);
        const lv_img_dsc_t *asset = cue_icon(panel_profile_icon(visual->icon));
        if (asset != NULL) lv_obj_align(panel_image(button, asset, PANEL_TEXT), LV_ALIGN_LEFT_MID, 10, 0);
        lv_obj_t *label = lv_label_create(button);
        const lv_coord_t label_width = width - 54;
        const lv_font_t *font = panel_font(18);
        const lv_coord_t line_height = lv_font_get_line_height(font);
        const bool wraps = lv_txt_get_width(cue->label, strlen(cue->label), font, 0, LV_TEXT_FLAG_NONE) > label_width;
        const lv_coord_t label_height = wraps ? 2 * line_height : line_height;
        const lv_coord_t target_height = lv_font_get_line_height(panel_font(14));
        const lv_coord_t top = (height - label_height - target_height - 3) / 2;
        lv_label_set_text(label, cue->label);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_obj_set_size(label, label_width, label_height);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 42, top);
        lv_obj_t *target = lv_label_create(button);
        cue_ui->targets[index] = target;
        const char *target_name = NULL;
        if (binding != NULL) {
            for (size_t i = 0; i < cue_ui->profile.controller_count; ++i) {
                if (strcmp(binding->mac, cue_ui->profile.controllers[i].mac) == 0) {
                    target_name = display_controller(&cue_ui->profile.controllers[i]);
                    break;
                }
            }
        }
        const profile_group_t *group = panel_profile_cue_group(&cue_ui->profile,cue_ui->index * PROFILE_MAX_CUES + index);
        if (group) target_name = group->name;
        if (target_name) lv_label_set_text(target, target_name);
        else lv_label_set_text_static(target, binding ? "Controller unavailable" : "No controller assigned");
        lv_label_set_long_mode(target, LV_LABEL_LONG_DOT);
        lv_obj_set_width(target, label_width);
        lv_obj_set_style_text_font(target, panel_font(14), 0);
        lv_obj_set_style_text_color(target, lv_color_hex(PANEL_MUTED), 0);
        lv_obj_align(target, LV_ALIGN_TOP_LEFT, 42, top + label_height + 3);
        shown++;
    }
    update_cue_connections();
    update_lights_status();
    if (shown == 0) {
        lv_obj_t *empty = lv_label_create(cue_ui->grid);
        lv_label_set_text_static(empty, "No visible cues");
        lv_obj_center(empty);
    }
    lv_obj_clean(cue_ui->dots);
    if (page_count > 1) {
        lv_obj_clear_flag(cue_ui->previous, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(cue_ui->next, LV_OBJ_FLAG_HIDDEN);
        for (size_t index = 0; index < page_count; ++index) {
            lv_obj_t *dot = panel_button(cue_ui->dots, 44, 44);
            lv_obj_set_style_bg_opa(dot, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(dot, 0, 0);
            lv_obj_align(dot, LV_ALIGN_TOP_MID, (lv_coord_t)(44 * index) - (lv_coord_t)(22 * (page_count - 1)), 0);
            lv_obj_add_event_cb(dot, page_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)index);
            lv_obj_t *mark = lv_obj_create(dot);
            lv_obj_remove_style_all(mark);
            lv_obj_clear_flag(mark, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_size(mark, index == cue_ui->index ? 18 : 6, 6);
            lv_obj_set_style_radius(mark, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(mark, lv_color_hex(index == cue_ui->index ? interface_accent : PANEL_MUTED), 0);
            lv_obj_set_style_bg_opa(mark, index == cue_ui->index ? LV_OPA_COVER : LV_OPA_40, 0);
            lv_obj_center(mark);
        }
    } else {
        lv_obj_add_flag(cue_ui->previous, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cue_ui->next, LV_OBJ_FLAG_HIDDEN);
    }
    ESP_LOGI(TAG, "Cue page displayed: %s", labels->name);
}

static void change_cue_page(size_t index, int32_t direction)
{
    if (index == cue_ui->index) return;
    cancel_cue_confirmation();
    cue_ui->index = index;
    render_cue_page();
    animate_surface(cue_ui->grid, cue_page_motion, direction * CUE_ENTER_PX, 0, CUE_ENTER_MS, NULL);
}

static size_t adjacent_page(int32_t direction)
{
    const size_t count = cue_ui->profile.page_count;
    return (cue_ui->index + (direction < 0 ? count - 1 : 1)) % count;
}

/* Covered cue widgets can be rebuilt without changing profile or transport state. */
static void release_cue_widgets(void)
{
    if (colour_hides_cues) return;
    colour_hides_cues = true;
    cue_ui->selected = NULL;
    memset(cue_ui->buttons, 0, sizeof(cue_ui->buttons));
    memset(cue_ui->targets, 0, sizeof(cue_ui->targets));
    lv_obj_clean(cue_ui->grid);
    lv_obj_clean(cue_ui->dots);
}

static void colour_navigation(void)
{
    if (!panel_colour_ui_is_open() && colour_hides_cues) {
        colour_hides_cues = false;
        render_cue_page();
    }
    sync_navigation();
}

static void page_clicked(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    if (button == cue_ui->previous) {
        change_cue_page(adjacent_page(-1), -1);
    } else if (button == cue_ui->next) {
        change_cue_page(adjacent_page(1), 1);
    } else {
        const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
        change_cue_page(index, index > cue_ui->index ? 1 : -1);
    }
}

static void cue_swipe(lv_event_t *event)
{
    lv_indev_t *pointer = lv_event_get_indev(event);
    if (lv_indev_get_type(pointer) != LV_INDEV_TYPE_POINTER) return;
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        lv_indev_get_point(pointer, &cue_ui->swipe.origin);
        cue_ui->swipe.started = lv_tick_get();
        cue_ui->swipe.dx = cue_ui->swipe.dy = cue_ui->swipe.offset = 0;
        cue_ui->swipe.tracking = true;
        cue_ui->swipe.moved = false;
        return;
    }
    if (!cue_ui->swipe.tracking) return;
    if (code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED) {
        lv_point_t point;
        lv_indev_get_point(pointer, &point);
        cue_ui->swipe.dx = point.x - cue_ui->swipe.origin.x;
        cue_ui->swipe.dy = point.y - cue_ui->swipe.origin.y;
    }
    const int32_t dx = cue_ui->swipe.dx;
    const int32_t dy = cue_ui->swipe.dy;
    const bool horizontal = LV_ABS(dx) * 2 > LV_ABS(dy) * 3;
    if (dx * dx + dy * dy > SWIPE_SLOP_PX * SWIPE_SLOP_PX || code == LV_EVENT_PRESS_LOST) {
        cue_ui->swipe.moved = true;
        lv_obj_clear_state(lv_event_get_target(event), LV_STATE_PRESSED);
    }
    if (code == LV_EVENT_PRESSING) {
        const int32_t offset = cue_ui->swipe.moved && horizontal && cue_ui->profile.page_count > 1
            ? LV_CLAMP(-SWIPE_DRAG_MAX, dx / 3, SWIPE_DRAG_MAX) : 0;
        if (offset != cue_ui->swipe.offset) {
            lv_anim_del(cue_ui->grid, cue_page_motion);
            cue_ui->swipe.offset = offset;
            cue_page_motion(cue_ui->grid, offset);
        }
        return;
    }
    cue_ui->swipe.tracking = false;
    if (code == LV_EVENT_RELEASED && cue_ui->profile.page_count > 1 && horizontal &&
        LV_ABS(dx) >= SWIPE_COMMIT_PX && lv_tick_elaps(cue_ui->swipe.started) <= SWIPE_LIMIT_MS) {
        const int32_t direction = dx < 0 ? 1 : -1;
        /* Consume the release before rebuilding the grid that owned the press. */
        lv_indev_reset(pointer, lv_event_get_target(event));
        change_cue_page(adjacent_page(direction), direction);
    } else if (cue_ui->swipe.offset != 0) {
        animate_surface(cue_ui->grid, cue_page_motion, cue_ui->swipe.offset, 0, SWIPE_RETURN_MS, NULL);
    }
}

static lv_obj_t *page_button(lv_obj_t *parent, lv_align_t alignment, const lv_img_dsc_t *glyph)
{
    lv_obj_t *button = panel_button(parent, 40, 80);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_align(button, alignment, 0, 191);
    lv_obj_add_event_cb(button, page_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_center(panel_image(button, glyph, PANEL_MUTED));
    return button;
}

static esp_err_t start_wired_ethernet(void)
{
    esp_err_t result = esp_netif_init();
    if (result == ESP_OK) {
        result = esp_event_loop_create_default();
    }
    if (result == ESP_OK) {
        result = board_ethernet_ch390_init();
    }
    if (result == ESP_OK && !panel_network_eth_start()) result = ESP_FAIL;
    if (result == ESP_OK) {
        result = board_ethernet_ch390_try_start();
    }
    return result;
}

static void update_network_address(const char *status);

static void update_ethernet_status(lv_timer_t *timer)
{
    lv_obj_t *label = timer->user_data;
    char status[56];
    char url[24] = "";
    char ip[16];
    char mask_text[40] = "";
    uint32_t active_address, active_mask;
    bool setup_ready = false;
    const char *address = "";
    const char *address_label = "Ethernet IPv4";
    const char *message;
    if (ethernet_start_result != ESP_OK) {
        snprintf(status, sizeof(status), "Ethernet start failed (0x%x)", (unsigned)ethernet_start_result);
        message = "Ethernet unavailable";
    } else if (!board_ethernet_ch390_link_up()) {
        snprintf(status, sizeof(status), "Ethernet: no link");
        message = "Connect an Ethernet cable";
    } else if (!panel_network_eth_ipv4(&active_address, &active_mask)) {
        snprintf(status, sizeof(status), "Ethernet: waiting for an address");
        message = "Waiting for an Ethernet address";
    } else {
        snprintf(ip, sizeof(ip), "%u.%u.%u.%u", (unsigned)(active_address >> 24),
            (unsigned)(active_address >> 16 & 255), (unsigned)(active_address >> 8 & 255), (unsigned)(active_address & 255));
        snprintf(mask_text, sizeof(mask_text), "Subnet mask: %u.%u.%u.%u", (unsigned)(active_mask >> 24),
            (unsigned)(active_mask >> 16 & 255), (unsigned)(active_mask >> 8 & 255), (unsigned)(active_mask & 255));
        address = ip;
        const profile_identity_t *identity = profile_identity_get();
        if (web_start_result != ESP_OK || identity == NULL) {
            snprintf(status, sizeof(status), "Ethernet: %s (web unavailable)", ip);
            message = "Web setup unavailable";
        } else {
            snprintf(url, sizeof(url), "http://%s", ip);
            setup_ready = true;
            address = url;
            address_label = "Connect to";
            snprintf(status, sizeof(status), "Setup: %s", url);
            message = "to configure this device\nand connect to PixLite.";
        }
    }
    if (strcmp(lv_label_get_text(label), status) != 0) {
        lv_label_set_text(label, status);
    }
    update_network_address(status);
    const char *more_address = setup_ready ? url : status;
    if (strcmp(lv_label_get_text(more.address), more_address) != 0) lv_label_set_text(more.address, more_address);
    const char *access_address = address[0] ? address : status;
    if (strcmp(lv_label_get_text(more.access_address), access_address) != 0) {
        lv_label_set_text(more.access_address, access_address);
    }
    if (strcmp(lv_label_get_text(more.access_network), message) != 0) lv_label_set_text(more.access_network, message);
    if (strcmp(lv_label_get_text(setup.address), address) != 0) lv_label_set_text(setup.address, address);
    if (strcmp(lv_label_get_text(setup.connect), address_label) != 0) lv_label_set_text_static(setup.connect, address_label);
    if (strcmp(lv_label_get_text(setup.message), message) != 0) lv_label_set_text(setup.message, message);
    if (strcmp(setup.network, mask_text) != 0) {
        snprintf(setup.network, sizeof(setup.network), "%s", mask_text);
        lv_obj_invalidate(setup.surface);
    }
    if (address[0]) {
        if (lv_obj_has_flag(setup.address, LV_OBJ_FLAG_HIDDEN)) lv_obj_align(setup.message, LV_ALIGN_TOP_MID, 0, 282);
        lv_obj_clear_flag(setup.connect, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(setup.address, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (!lv_obj_has_flag(setup.address, LV_OBJ_FLAG_HIDDEN)) lv_obj_align(setup.message, LV_ALIGN_TOP_MID, 0, 238);
        lv_obj_add_flag(setup.connect, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(setup.address, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *wake_screen;
static lv_obj_t *wake_title;
#ifdef ESP_PLATFORM
static lv_obj_t *wake_art;
static lv_img_dsc_t wake_image = {
    .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = SCREENSAVER_SIDE, .h = SCREENSAVER_SIDE},
    .data_size = SCREENSAVER_BYTES,
};
#endif

enum { ADMIN_IDLE_MS = 300000, CUE_REMOVAL_MS = 30000, WEB_CODE_REVEAL_MS = 120000 };
typedef enum { ADMIN_SAVE_DISPLAY, ADMIN_SAVE_SLEEP, ADMIN_SAVE_CUE, ADMIN_REMOVE_CUE, ADMIN_SAVE_LANGUAGE, ADMIN_ADD_PIXLITE } admin_change_t;
static const uint32_t accent_presets[]={0,0x3564C9,0x187B66,0x875BCD,0xE8E8E9};
static const unsigned idle_options[] = {0, 1, 5, 15};
static panel_profile_t *admin_snapshot;
static panel_profile_t *refresh_snapshot;
static lv_obj_t *menu_button(lv_obj_t *parent, const char *title, lv_coord_t width, lv_coord_t height);
static void draw_admin_cues(void);
static void wait_for_pointer_release(void);
static void set_button_enabled(lv_obj_t *button, bool enabled);
static void open_cue_binding(lv_event_t *event);
static void open_cue_media_picker(size_t index);
static void cancel_admin_media(void);
static bool admin_media_open(void);
static struct {
    lv_obj_t *surface;
    lv_obj_t *pin;
    lv_obj_t *message;
    lv_obj_t *keys;
    lv_obj_t *display;
    lv_obj_t *slider;
    lv_obj_t *level;
    lv_obj_t *home;
    lv_obj_t *accent;
    lv_obj_t *save;
    lv_obj_t *back;
    lv_obj_t *menu, *title;
    struct {lv_obj_t *screen,*save,*message,*rows[3];unsigned selected;} language;
    struct {
        lv_obj_t *screen, *enabled, *title, *idle_label, *idle, *keyboard, *message, *save, *back;
#ifdef ESP_PLATFORM
        lv_obj_t *artwork;
        uint32_t artwork_revision;
#endif
    } sleep;
    lv_obj_t *cue_screen;
    lv_obj_t *cue_page;
    lv_obj_t *cue;
    lv_obj_t *position;
    lv_obj_t *visibility;
    lv_obj_t *rename;
    lv_obj_t *cue_label;
    lv_obj_t *label_screen;
    lv_obj_t *label_input;
    lv_obj_t *label_message;
    lv_obj_t *keyboard;
    lv_obj_t *choose_binding;
    lv_obj_t *appearance;
    profile_cue_visual_t visual_draft;
    struct {
        lv_obj_t *screen, *icon, *accent, *preview, *image;
        uint32_t saved_accent;
        unsigned page, cue, position, visibility;
    } style;
    struct {
        lv_obj_t *screen, *kind, *controller, *next;
        unsigned page, cue, position, visibility;
    } action_picker;
    profile_cue_playback_t binding_draft;
    profile_cue_colour_t colour_draft;
    bool colour_staging;
    char label_draft[PROFILE_LABEL_BYTES];
    lv_obj_t *cue_save;
    lv_obj_t *cue_remove;
    lv_obj_t *cue_add;
    lv_obj_t *cue_message;
    struct {
        lv_obj_t *screen;
        uint32_t opened;
        unsigned page;
        unsigned cue;
    } removal;
    char entered[9];
    size_t length;
    unsigned generation;
    uint32_t activity;
    bool verifying;
    bool waiting;
    bool discover_after_sign_in;
    bool saving;
    uint32_t revision;
    unsigned brightness;
    uint32_t saved_accent;
    unsigned home_page;
    unsigned idle_minutes;
    bool wake_enabled;
    char wake_message[PROFILE_WAKE_TITLE_BYTES];
    struct {
        unsigned generation;
        uint32_t revision;
        unsigned brightness;
        unsigned language;
        uint32_t interface_accent;
        unsigned home_page;
        unsigned idle_minutes;
        bool wake_enabled;
        char wake_message[PROFILE_WAKE_TITLE_BYTES];
        admin_change_t kind;
        unsigned page;
        unsigned cue;
        unsigned position;
        bool visible;
        char label[PROFILE_LABEL_BYTES];
        bool change_binding;
        profile_cue_playback_t binding;
        profile_cue_colour_t colour;
        profile_cue_visual_t visual;
        profile_controller_t controller;
        esp_err_t result;
        atomic_bool done;
    } change;
    struct {
        unsigned char code[8];
        size_t length;
        unsigned generation;
        profile_auth_result_t result;
        atomic_bool done;
    } attempt;
} admin;

enum { NETWORK_APPLY, NETWORK_KEEP, NETWORK_RESTORE, NETWORK_RECONCILE, NETWORK_ADAR_CHECK };
static struct {
    panel_network_t state;
    panel_network_settings_t candidate;
    uint32_t revision;
    uint64_t reconciled_ms;
    unsigned action;
    atomic_uint generation;
    atomic_uint activity_ms;
    atomic_bool done;
    bool available, running, leased, succeeded, address_conflict, address_failed, web_owned, adar_owned, adar_decided, adar_waiting;
    adar_command_t adar_wait;
    uint32_t adar_ticket;
    char web_token[PANEL_NETWORK_WEB_TOKEN_BYTES];
    lv_obj_t *screen, *active, *mode, *fields[4], *apply, *keep, *rollback, *message, *adar_button, *services_button;
    lv_obj_t *keypad, *error;
    panel_ipv4_editor_t ipv4;
    unsigned field;
    char draft[4][16];
} network;

static struct {
    lv_obj_t *screen, *toggle, *name, *message, *save, *keyboard;
    adar_policy_t original;
    bool running, failed;
    struct { adar_policy_t policy; unsigned generation; uint32_t epoch;
        uint64_t offered_ms; esp_err_t result; atomic_bool done; } change;
} adar_ui;
static void close_adar_ui(void);
static void poll_adar_ui(void);
static void sync_backlight(void);

static struct {
    lv_obj_t *screen, *acknowledge, *confirm, *cancel, *message;
    unsigned generation;
    uint32_t revision, opened;
    int64_t offered, deadline;
    bool working, quiesced, restarted, reported;
    esp_err_t result;
    atomic_bool done;
} factory_reset;
static bool reset_clients_idle(void);
static void show_admin_menu(void);

static bool reset_authorized(void)
{
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return false;
#else
    return false;
#endif
    return admin.generation && admin.generation == profile_auth_generation() &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS && admin.revision == panel_profile_revision() &&
        !admin.verifying && !admin.saving && !network.running && !network.leased &&
        !network.screen && !network.adar_waiting && !adar_ui.running &&
        !cue_playback.pending && !cue_playback.running && reset_clients_idle() &&
        !admin.cue_screen && !admin.sleep.screen && !admin.language.screen && !factory_reset.working &&
        first_frame_drawn;
}

static void close_factory_reset(void)
{
    if (factory_reset.working) return;
    if (factory_reset.screen) lv_obj_del(factory_reset.screen);
    factory_reset.screen = factory_reset.acknowledge = factory_reset.confirm = NULL;
    factory_reset.cancel = factory_reset.message = NULL;
    factory_reset.generation = 0;
}

static void cancel_factory_reset(lv_event_t *event)
{
    (void)event;
    if (factory_reset.working) return;
    close_factory_reset();
    show_admin_menu();
}

static esp_err_t prepare_factory_reset(void *context)
{
    (void)context;
    factory_reset.quiesced = true;
    const int64_t now = esp_timer_get_time();
    if (now < factory_reset.offered || now >= factory_reset.deadline ||
        factory_reset.revision != panel_profile_revision()) return ESP_ERR_INVALID_STATE;
    return panel_factory_reset_request();
}

static void store_factory_reset(void *context)
{
    (void)context;
    factory_reset.result = profile_auth_quiesce(factory_reset.generation, prepare_factory_reset, NULL);
    atomic_store(&factory_reset.done, true);
    vTaskDelete(NULL);
}

static void restart_after_reset(lv_event_t *event)
{
    (void)event;
    if (!factory_reset.working || !factory_reset.quiesced || factory_reset.restarted) return;
    factory_reset.restarted = true;
    esp_restart();
}

static void confirm_factory_reset(lv_event_t *event)
{
    (void)event;
    if (!factory_reset.screen || !reset_authorized() ||
        factory_reset.generation != admin.generation || factory_reset.revision != admin.revision ||
        lv_tick_elaps(factory_reset.opened) >= CUE_REMOVAL_MS ||
        !lv_obj_has_state(factory_reset.acknowledge, LV_STATE_CHECKED)) return;
    if (!panel_network_reserve()) {
        lv_label_set_text_static(factory_reset.message, "Panel busy. Finish the pending operation first.");
        return;
    }
    factory_reset.working = true;
    factory_reset.quiesced = factory_reset.restarted = factory_reset.reported = false;
    atomic_store(&factory_reset.done, false);
    lv_obj_add_state(factory_reset.confirm, LV_STATE_DISABLED);
    lv_obj_add_state(factory_reset.cancel, LV_STATE_DISABLED);
    lv_obj_add_state(factory_reset.acknowledge, LV_STATE_DISABLED);
    lv_label_set_text_static(factory_reset.message, "Preparing reset. Keep power connected.");
    if (xTaskCreate(store_factory_reset, "panel-reset", 4096, NULL, 2, NULL) != pdPASS) {
        panel_network_release();
        factory_reset.working = false;
        close_factory_reset();
        show_admin_menu();
        lv_label_set_text_static(admin.message, "Reset could not start. Settings unchanged.");
    }
}

static void acknowledge_factory_reset(lv_event_t *event)
{
    (void)event;
    if (!factory_reset.screen || factory_reset.working) return;
    if (reset_authorized() && lv_tick_elaps(factory_reset.opened) < CUE_REMOVAL_MS &&
        lv_obj_has_state(factory_reset.acknowledge, LV_STATE_CHECKED))
        lv_obj_clear_state(factory_reset.confirm, LV_STATE_DISABLED);
    else lv_obj_add_state(factory_reset.confirm, LV_STATE_DISABLED);
}

static void open_factory_reset(lv_event_t *event)
{
    (void)event;
    if (factory_reset.screen || !reset_authorized()) return;
    admin.activity = lv_tick_get();
    factory_reset.opened = admin.activity;
    factory_reset.offered = esp_timer_get_time();
    if (factory_reset.offered < 0 || factory_reset.offered > INT64_MAX - 30000000) {
        lv_label_set_text_static(admin.message, "Clock unavailable. Restart panel.");
        return;
    }
    factory_reset.deadline = factory_reset.offered + 30000000;
    factory_reset.generation = admin.generation;
    factory_reset.revision = admin.revision;
    lv_dropdown_close(admin.home);
    lv_dropdown_close(admin.accent);
    factory_reset.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(factory_reset.screen);
    lv_obj_set_size(factory_reset.screen, 480, 480);
    lv_obj_set_style_bg_color(factory_reset.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(factory_reset.screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(factory_reset.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(factory_reset.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *heading = lv_label_create(factory_reset.screen);
    lv_label_set_text_static(heading, "Factory reset");
    lv_obj_set_style_text_font(heading, panel_font(20), 0);
    lv_obj_set_pos(heading, 16, 16);
    lv_obj_t *warning = lv_label_create(factory_reset.screen);
    lv_label_set_text_static(warning, "Remove saved controllers, cues,\ndisplay and network settings, and\nall panel access codes.\n\nFirmware and device identity stay.\nPixLite playback/files are unchanged.");
    lv_obj_set_width(warning, 448);
    lv_obj_set_style_text_font(warning, panel_font(16), 0);
    lv_obj_set_pos(warning, 16, 78);
    lv_obj_t *defaults = lv_label_create(factory_reset.screen);
    lv_label_set_text_static(defaults, "Admin returns to 000000.\nWeb access returns to the hardware code.");
    lv_obj_set_style_text_color(defaults, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_set_style_text_font(defaults, panel_font(14), 0);
    lv_obj_set_pos(defaults, 16, 238);
    factory_reset.acknowledge = lv_checkbox_create(factory_reset.screen);
    lv_checkbox_set_text(factory_reset.acknowledge, "I understand this clears the panel");
    lv_obj_set_style_text_font(factory_reset.acknowledge, panel_font(16), 0);
    lv_obj_set_pos(factory_reset.acknowledge, 16, 308);
    lv_obj_add_event_cb(factory_reset.acknowledge, acknowledge_factory_reset, LV_EVENT_VALUE_CHANGED, NULL);
    factory_reset.message = lv_label_create(factory_reset.screen);
    lv_obj_set_width(factory_reset.message, 448);
    lv_obj_set_style_text_font(factory_reset.message, panel_font(14), 0);
    lv_obj_set_pos(factory_reset.message, 16, 358);
    lv_label_set_text_static(factory_reset.message, "Export a backup first. Confirm within 30 seconds.");
    factory_reset.cancel = menu_button(factory_reset.screen, "Back", 216, 56);
    panel_footer_action(factory_reset.cancel, false);
    lv_obj_add_event_cb(factory_reset.cancel, cancel_factory_reset, LV_EVENT_SHORT_CLICKED, NULL);
    factory_reset.confirm = menu_button(factory_reset.screen, "Factory reset", 216, 56);
    panel_footer_action(factory_reset.confirm, true);
    panel_primary(factory_reset.confirm);
    lv_obj_add_state(factory_reset.confirm, LV_STATE_DISABLED);
    lv_obj_add_event_cb(factory_reset.confirm, confirm_factory_reset, LV_EVENT_SHORT_CLICKED, NULL);
}

static void close_network(void);
static void open_network(lv_event_t *event);
static void poll_network(void);
static void start_network(void);

static void close_admin_sleep(void)
{
    if (admin.sleep.screen) {
        lv_dropdown_close(admin.sleep.idle);
        lv_obj_del(admin.sleep.screen);
    }
    memset(&admin.sleep, 0, sizeof(admin.sleep));
}

static void open_admin_sleep(lv_event_t *event);

static void destroy_admin_cues(void)
{
    if (admin.colour_staging) {
        admin.colour_staging = false;
        panel_colour_ui_close();
    }
    if (admin.action_picker.screen) {
        lv_dropdown_close(admin.action_picker.kind);
        lv_dropdown_close(admin.action_picker.controller);
        lv_obj_del(admin.action_picker.screen);
        admin.action_picker.screen = NULL;
    }
    if (admin.style.screen) {
        lv_dropdown_close(admin.style.icon);
        lv_dropdown_close(admin.style.accent);
        lv_obj_del(admin.style.screen);
        admin.style.screen = NULL;
    }
    if (admin.cue_screen == NULL) return;
    cancel_admin_media();
    lv_dropdown_close(admin.cue_page);
    lv_dropdown_close(admin.cue);
    lv_dropdown_close(admin.position);
    lv_dropdown_close(admin.visibility);
    lv_obj_del(admin.cue_screen);
    admin.cue_screen = NULL;
    admin.cue_add = NULL;
    admin.label_screen = NULL;
    admin.style.screen = NULL;
    admin.removal.screen = NULL;
}

static void close_admin_language(void);
static void open_admin_language(lv_event_t *event);

static void open_admin_cues(lv_event_t *event);
static void open_admin_display(lv_event_t *event);
static void open_admin_pixlites(lv_event_t *event);
static void scan_admin_pixlites(lv_event_t *event);
static void close_admin_pixlites(void);
static void finish_admin_pixlite_save(void);
static struct {
    lv_obj_t *screen, *choice, *scan, *add, *message;
    adar_roster_t choices;
} admin_pixlites;

enum { ADMIN_MENU_PIXLITES, ADMIN_MENU_CUES, ADMIN_MENU_NETWORK, ADMIN_MENU_DISPLAY,
    ADMIN_MENU_SLEEP, ADMIN_MENU_LANGUAGE, ADMIN_MENU_RESET };
static const struct {const char *label; lv_event_cb_t open;} admin_sections[] = {
    [ADMIN_MENU_PIXLITES] = {"PixLites", open_admin_pixlites},
    [ADMIN_MENU_CUES] = {"Configure cues", open_admin_cues},
    [ADMIN_MENU_NETWORK] = {"Network settings", open_network},
    [ADMIN_MENU_DISPLAY] = {"Display settings", open_admin_display},
    [ADMIN_MENU_SLEEP] = {"Sleep screen", open_admin_sleep},
    [ADMIN_MENU_LANGUAGE] = {"Language", open_admin_language},
    [ADMIN_MENU_RESET] = {"Factory reset", open_factory_reset},
};

static bool admin_session_active(void)
{
    return admin.generation && admin.generation == profile_auth_generation() &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS && !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN);
}

static void close_admin_menu(void)
{
    if (admin.menu) lv_obj_del(admin.menu);
    admin.menu = NULL;
}

static void select_admin_option(lv_event_t *event)
{
    if (!admin.menu || !admin_session_active() || admin.saving) return;
    const unsigned selected = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    if (selected >= sizeof(admin_sections) / sizeof(admin_sections[0])) return;
    if (admin.revision != panel_profile_revision() && selected != ADMIN_MENU_NETWORK) {
        lv_label_set_text_static(admin.message, "Profile changed. Reopen Admin settings.");
        return;
    }
    if ((network.leased && selected != ADMIN_MENU_NETWORK) || network.running) return;
    admin.activity = lv_tick_get();
    close_admin_menu();
    admin_sections[selected].open(NULL);
    if (!admin.sleep.screen && !admin.cue_screen && !admin.language.screen && !factory_reset.screen &&
        !network.screen && !admin_pixlites.screen && lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN)) {
        show_admin_menu();
        lv_label_set_text_static(admin.message, "Panel busy. Finish the pending operation first.");
    }
}

static void show_admin_menu(void)
{
    if (admin.menu || !admin_session_active()) return;
    wait_for_pointer_release();
    admin.activity = lv_tick_get();
    lv_label_set_text_static(admin.title, "Admin settings");
    lv_label_set_text_static(admin.message, "");
    lv_obj_align(admin.message, LV_ALIGN_TOP_LEFT, 16, 56);
    panel_header_action(admin.back);
    lv_obj_t *menu = admin.menu = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(menu);
    lv_obj_set_pos(menu, 0, 88);
    lv_obj_set_size(menu, 480, 376);
    lv_obj_clear_flag(menu, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    for (size_t i = 0; i < sizeof(admin_sections) / sizeof(admin_sections[0]); ++i) {
        const char *label = admin_sections[i].label;
        lv_obj_t *button = menu_button(menu, label, 448, 48);
        lv_obj_set_pos(button, 16, 54 * i);
        if ((i == ADMIN_MENU_CUES && !admin_snapshot->controller_count) ||
            (i == ADMIN_MENU_NETWORK && !network.available)) lv_obj_add_state(button, LV_STATE_DISABLED);
        lv_obj_t *caption = lv_obj_get_child(button, 0);
        panel_caption(caption, label, 372);
        lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_align(caption, LV_ALIGN_LEFT_MID, 16, 0);
        lv_obj_align(panel_image(button, &art_chevron_right, PANEL_MUTED), LV_ALIGN_RIGHT_MID, -16, 0);
        lv_obj_add_event_cb(button, select_admin_option, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
    }
}

static void close_admin(void)
{
    if (factory_reset.working) return;
    close_admin_menu();
    close_admin_pixlites();
    panel_services_ui_close();
    close_admin_language();
    close_factory_reset();
    close_network();
    close_admin_sleep();
    mbedtls_platform_zeroize(admin.entered, sizeof(admin.entered));
    admin.length = 0;
    admin.generation = 0;
    admin.waiting = false;
    admin.discover_after_sign_in = false;
    lv_label_set_text_static(admin.pin, "");
    lv_dropdown_close(admin.home);
    lv_dropdown_close(admin.accent);
    destroy_admin_cues();
    lv_obj_add_flag(admin.display, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.save, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.surface, LV_OBJ_FLAG_HIDDEN);
    panel_profile_snapshot(refresh_snapshot);
    apply_interface_accent(panel_profile_accent(refresh_snapshot));
    sync_backlight();
    sync_navigation();
}

static void enable_admin_display_controls(void)
{
    lv_obj_clear_state(admin.slider, LV_STATE_DISABLED);
    lv_obj_clear_state(admin.home, LV_STATE_DISABLED);
    lv_obj_clear_state(admin.accent, LV_STATE_DISABLED);
}

static void admin_display_controls(void)
{
    lv_label_set_text_static(admin.title,"Display settings");
    lv_obj_align(admin.message, LV_ALIGN_TOP_MID, 0, 70);
    lv_slider_set_value(admin.slider, admin.brightness, LV_ANIM_OFF);
    lv_label_set_text_fmt(admin.level, "Screen brightness %u%%", admin.brightness);
    lv_dropdown_set_selected(admin.home, admin.home_page);
    unsigned selected_accent=5;
    for(unsigned i=0;i<5;++i)if(admin.saved_accent==accent_presets[i])selected_accent=i;
    lv_dropdown_set_options_static(admin.accent,"Advatek orange\nBlue\nTeal\nViolet\nSilver\nSaved colour");
    lv_dropdown_set_selected(admin.accent,selected_accent);
    lv_obj_add_state(admin.save, LV_STATE_DISABLED);
    enable_admin_display_controls();
    lv_obj_clear_flag(admin.display, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(admin.save, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(admin.surface);
}

static void open_admin_display(lv_event_t *event)
{
    (void)event;
    lv_label_set_text_static(admin.message, "Adjust display settings, then save");
    admin_display_controls();
}

static bool assign_new_cue_id(const panel_profile_t *profile, char id[PROFILE_CUE_ID_BYTES])
{
    const uint32_t high = esp_random();
    const uint32_t low = esp_random();
    snprintf(id, PROFILE_CUE_ID_BYTES, "cue-%08lx%08lx", (unsigned long)high, (unsigned long)low);
    for (size_t page = 0; page < profile->page_count; ++page) {
        for (size_t cue = 0; cue < profile->pages[page].cue_count; ++cue) {
            if (strcmp(profile->pages[page].cues[cue].id, id) == 0) return false;
        }
    }
    return true;
}

static bool edit_saved_cue(panel_profile_t *profile, unsigned page_index, unsigned cue_index,
                           unsigned position, bool visible, const char *label,
                           const profile_cue_playback_t *replacement, const profile_cue_visual_t *visual,
                           const profile_cue_colour_t *colour)
{
    if (page_index >= profile->page_count || !panel_profile_valid_label(label, PROFILE_LABEL_BYTES)) return false;
    profile_page_t *page = &profile->pages[page_index];
    if (cue_index > page->cue_count) return false;
    const bool adding = cue_index == page->cue_count;
    if (position >= page->cue_count + adding ||
        (adding && (!replacement || page->cue_count == PROFILE_MAX_CUES))) return false;
    profile_cue_t cue = {0};
    const size_t base = page_index * PROFILE_MAX_CUES;
    const profile_cue_colour_t selected_colour = *colour;
    const uint8_t selected_group = profile->cue_groups[base + cue_index];
    const uint8_t selected_media = profile->group_media[base + cue_index];
    char selected_files[PROFILE_MAX_CONTROLLERS][PIXLITE_MEDIA_NAME_BYTES];
    memcpy(selected_files, profile->group_files[base + cue_index], sizeof(selected_files));
    if (adding) {
        if (!assign_new_cue_id(profile, cue.id)) return false;
    } else {
        cue = page->cues[cue_index];
    }
    if (replacement) {
        const unsigned slot = page_index * PROFILE_MAX_CUES + cue_index;
        size_t index = 0;
        while (index < profile->playback_count && profile->playback[index].slot != slot) ++index;
        if (index == sizeof(profile->playback) / sizeof(profile->playback[0])) return false;
        profile->playback[index] = *replacement;
        profile->playback[index].slot = slot;
        if (index == profile->playback_count) ++profile->playback_count;
    }
    cue.visible = visible;
    strcpy(cue.label, label);
    if (adding) ++page->cue_count;
    if (cue_index < position) {
        memmove(&page->cues[cue_index], &page->cues[cue_index + 1],
                (position - cue_index) * sizeof(cue));
    } else if (position < cue_index) {
        memmove(&page->cues[position + 1], &page->cues[position],
                (cue_index - position) * sizeof(cue));
    }
    if (cue_index < position) memmove(&profile->visuals[base + cue_index], &profile->visuals[base + cue_index + 1],
        (position - cue_index) * sizeof(*visual));
    else if (position < cue_index) memmove(&profile->visuals[base + position + 1], &profile->visuals[base + position],
        (cue_index - position) * sizeof(*visual));
    profile->visuals[base + position] = *visual;
    if (cue_index < position) memmove(&profile->colours[base + cue_index], &profile->colours[base + cue_index + 1],
        (position - cue_index) * sizeof(*colour));
    else if (position < cue_index) memmove(&profile->colours[base + position + 1], &profile->colours[base + position],
        (cue_index - position) * sizeof(*colour));
    profile->colours[base + position] = selected_colour;
    /* Group mappings travel with the cue, including native label/style edits. */
    if (cue_index < position) {
        memmove(&profile->cue_groups[base + cue_index], &profile->cue_groups[base + cue_index + 1], position - cue_index);
        memmove(&profile->group_media[base + cue_index], &profile->group_media[base + cue_index + 1], position - cue_index);
        memmove(&profile->group_files[base + cue_index], &profile->group_files[base + cue_index + 1],
            (position - cue_index) * sizeof(selected_files));
    } else if (position < cue_index) {
        memmove(&profile->cue_groups[base + position + 1], &profile->cue_groups[base + position], cue_index - position);
        memmove(&profile->group_media[base + position + 1], &profile->group_media[base + position], cue_index - position);
        memmove(&profile->group_files[base + position + 1], &profile->group_files[base + position],
            (cue_index - position) * sizeof(selected_files));
    }
    profile->cue_groups[base + position] = replacement ? 0 : selected_group;
    profile->group_media[base + position] = replacement ? 0 : selected_media;
    if (replacement) memset(profile->group_files[base + position], 0, sizeof(selected_files));
    else memcpy(profile->group_files[base + position], selected_files, sizeof(selected_files));
    page->cues[position] = cue;
    for (size_t i = 0; i < profile->playback_count; ++i) {
        profile_cue_playback_t *binding = &profile->playback[i];
        if (binding->slot / PROFILE_MAX_CUES != page_index) continue;
        const unsigned index = binding->slot % PROFILE_MAX_CUES;
        if (index == cue_index) binding->slot = page_index * PROFILE_MAX_CUES + position;
        else if (cue_index < index && index <= position) --binding->slot;
        else if (position <= index && index < cue_index) ++binding->slot;
    }
    for (size_t i = 1; i < profile->playback_count; ++i) {
        const profile_cue_playback_t binding = profile->playback[i];
        size_t index = i;
        while (index > 0 && profile->playback[index - 1].slot > binding.slot) {
            profile->playback[index] = profile->playback[index - 1];
            --index;
        }
        profile->playback[index] = binding;
    }
    return true;
}

static bool remove_saved_cue(panel_profile_t *profile, unsigned page_index, unsigned cue_index)
{
    if (page_index >= profile->page_count) return false;
    profile_page_t *page = &profile->pages[page_index];
    if (cue_index >= page->cue_count) return false;
    --page->cue_count;
    if (cue_index < page->cue_count) {
        memmove(&page->cues[cue_index], &page->cues[cue_index + 1],
                (page->cue_count - cue_index) * sizeof(page->cues[0]));
    }
    memset(&page->cues[page->cue_count], 0, sizeof(page->cues[0]));
    const size_t base = page_index * PROFILE_MAX_CUES;
    memmove(&profile->visuals[base + cue_index], &profile->visuals[base + cue_index + 1],
        (page->cue_count - cue_index) * sizeof(profile->visuals[0]));
    memset(&profile->visuals[base + page->cue_count], 0, sizeof(profile->visuals[0]));
    memmove(&profile->colours[base + cue_index], &profile->colours[base + cue_index + 1],
        (page->cue_count - cue_index) * sizeof(profile->colours[0]));
    memset(&profile->colours[base + page->cue_count], 0, sizeof(profile->colours[0]));
    memmove(&profile->cue_groups[base + cue_index], &profile->cue_groups[base + cue_index + 1], page->cue_count - cue_index);
    memmove(&profile->group_media[base + cue_index], &profile->group_media[base + cue_index + 1], page->cue_count - cue_index);
    memmove(&profile->group_files[base + cue_index], &profile->group_files[base + cue_index + 1],
        (page->cue_count - cue_index) * sizeof(profile->group_files[0]));
    profile->cue_groups[base + page->cue_count] = profile->group_media[base + page->cue_count] = 0;
    memset(profile->group_files[base + page->cue_count], 0, sizeof(profile->group_files[0]));
    const unsigned slot = page_index * PROFILE_MAX_CUES + cue_index;
    size_t next = 0;
    for (size_t i = 0; i < profile->playback_count; ++i) {
        profile_cue_playback_t binding = profile->playback[i];
        if (binding.slot == slot) continue;
        if (binding.slot > slot && binding.slot / PROFILE_MAX_CUES == page_index) --binding.slot;
        profile->playback[next++] = binding;
    }
    profile->playback_count = next;
    return true;
}

static bool can_add_pixlite(const panel_profile_t *profile, const profile_controller_t *candidate)
{
    if (profile->controller_count >= PROFILE_MAX_CONTROLLERS) return false;
    for (size_t index = 0; index < profile->controller_count; ++index) {
        const profile_controller_t *saved = &profile->controllers[index];
        if (!strcmp(saved->mac, candidate->mac) || !strcmp(saved->ip, candidate->ip)) return false;
    }
    return true;
}

static esp_err_t save_admin_settings(void *context)
{
    (void)context;
    panel_profile_t *profile = panel_memory_allocate(sizeof(*profile));
    if (profile == NULL) return ESP_ERR_NO_MEM;
    panel_profile_snapshot(profile);
    esp_err_t result = ESP_ERR_INVALID_VERSION;
    if (profile->revision == admin.change.revision) {
        if (admin.change.kind == ADMIN_ADD_PIXLITE) {
            if (can_add_pixlite(profile, &admin.change.controller)) {
                /* Append to preserve existing group membership indices. */
                profile->controllers[profile->controller_count++] = admin.change.controller;
                result = panel_profile_save(profile);
            } else {
                result = ESP_ERR_INVALID_STATE;
            }
        } else if (admin.change.kind == ADMIN_SAVE_LANGUAGE) {
            profile->language=admin.change.language;result=panel_profile_save(profile);
        } else if (admin.change.kind == ADMIN_REMOVE_CUE) {
            result = remove_saved_cue(profile, admin.change.page, admin.change.cue)
                ? panel_profile_save(profile) : ESP_ERR_INVALID_STATE;
        } else if (admin.change.kind == ADMIN_SAVE_CUE) {
            result = edit_saved_cue(profile, admin.change.page, admin.change.cue,
                                    admin.change.position, admin.change.visible, admin.change.label,
                                    admin.change.change_binding ? &admin.change.binding : NULL, &admin.change.visual, &admin.change.colour)
                ? panel_profile_save(profile) : ESP_ERR_INVALID_STATE;
        } else if (admin.change.kind == ADMIN_SAVE_SLEEP) {
            profile->wake_enabled = admin.change.wake_enabled;
            profile->idle_minutes = admin.change.idle_minutes;
            strcpy(profile->wake_title, admin.change.wake_message);
            result = panel_profile_save(profile);
        } else {
            profile->brightness = admin.change.brightness;
            profile->interface_accent = admin.change.interface_accent;
            profile->home_page = admin.change.home_page;
            result = panel_profile_save(profile);
        }
    }
    free(profile);
    return result;
}

static void admin_store(void *context)
{
    (void)context;
    admin.change.result = profile_auth_apply(admin.change.generation, save_admin_settings, NULL);
    atomic_store(&admin.change.done, true);
    vTaskDelete(NULL);
}

static void close_admin_language(void)
{if(admin.language.screen)lv_obj_del(admin.language.screen);memset(&admin.language,0,sizeof(admin.language));}
static void back_admin_language(lv_event_t *event)
{
    (void)event;
    if (admin.saving) return;
    close_admin_language();
    show_admin_menu();
}
static void select_admin_language(lv_event_t *event)
{
    if(!admin.language.screen||admin.saving||admin.generation!=profile_auth_generation()||lv_tick_elaps(admin.activity)>=ADMIN_IDLE_MS)return;
    admin.activity=lv_tick_get();admin.language.selected=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    for(unsigned i=0;i<3;++i){if(i==admin.language.selected)lv_obj_add_state(admin.language.rows[i],LV_STATE_CHECKED);else lv_obj_clear_state(admin.language.rows[i],LV_STATE_CHECKED);}
    if(admin.language.selected==admin_snapshot->language)lv_obj_add_state(admin.language.save,LV_STATE_DISABLED);else lv_obj_clear_state(admin.language.save,LV_STATE_DISABLED);
}
static void save_admin_language(lv_event_t *event)
{
    (void)event;
    if(!admin.language.screen||admin.saving||admin.generation!=profile_auth_generation()||admin.revision!=panel_profile_revision()||lv_tick_elaps(admin.activity)>=ADMIN_IDLE_MS||lv_obj_has_state(admin.language.save,LV_STATE_DISABLED))return;
    admin.change.generation=admin.generation;admin.change.revision=admin.revision;admin.change.kind=ADMIN_SAVE_LANGUAGE;admin.change.language=admin.language.selected;
    atomic_store(&admin.change.done,false);admin.saving=true;admin.activity=lv_tick_get();
    lv_obj_add_state(admin.language.save,LV_STATE_DISABLED);
    if(xTaskCreate(admin_store,"panel-language",4096,NULL,2,NULL)!=pdPASS){admin.saving=false;lv_label_set_text_static(admin.language.message,"Could not save. Reopen Admin settings.");}
}
static void open_admin_language(lv_event_t *event)
{
    (void)event;
    if(!admin.generation||admin.generation!=profile_auth_generation()||lv_tick_elaps(admin.activity)>=ADMIN_IDLE_MS||admin.saving||admin.cue_screen||admin.sleep.screen||network.screen||factory_reset.screen||admin.language.screen)return;
    admin.activity=lv_tick_get();admin.language.selected=admin_snapshot->language;
    lv_dropdown_close(admin.home);lv_dropdown_close(admin.accent);
    lv_obj_t *screen=lv_obj_create(admin.surface);admin.language.screen=screen;lv_obj_remove_style_all(screen);lv_obj_set_size(screen,480,480);lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen,lv_color_hex(PANEL_BACKGROUND),0);lv_obj_set_style_bg_opa(screen,LV_OPA_COVER,0);lv_obj_add_flag(screen,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title=lv_label_create(screen);lv_label_set_text_static(title,"Language");lv_obj_set_style_text_font(title,panel_font(20),0);lv_obj_set_pos(title,16,16);
    admin.language.message=lv_label_create(screen);lv_obj_set_width(admin.language.message,448);lv_obj_set_pos(admin.language.message,16,60);lv_label_set_text_static(admin.language.message,"Choose a language, then Save.");
    lv_obj_t *list=lv_obj_create(screen);lv_obj_remove_style_all(list);lv_obj_set_pos(list,16,112);lv_obj_set_size(list,448,268);lv_obj_set_scroll_dir(list,LV_DIR_VER);lv_obj_set_scrollbar_mode(list,LV_SCROLLBAR_MODE_AUTO);
    static const char *names[]={"English (US)","Français (Beta)","Español (Beta)"};
    for(unsigned i=0;i<3;++i){lv_obj_t *row=menu_button(list,"",448,56);admin.language.rows[i]=row;lv_obj_set_pos(row,0,i*68);lv_label_set_text(lv_obj_get_child(row,0),names[i]);
        lv_obj_set_style_border_color(row,lv_color_hex(interface_accent),LV_STATE_CHECKED);lv_obj_add_event_cb(row,select_admin_language,LV_EVENT_SHORT_CLICKED,(void *)(uintptr_t)i);if(i==admin.language.selected)lv_obj_add_state(row,LV_STATE_CHECKED);}
    lv_obj_t *back=menu_button(screen,"Back",96,44);panel_header_action(back);lv_obj_add_event_cb(back,back_admin_language,LV_EVENT_SHORT_CLICKED,NULL);
    admin.language.save=menu_button(screen,"Save",216,48);panel_footer_action(admin.language.save,true);panel_primary(admin.language.save);lv_obj_add_state(admin.language.save,LV_STATE_DISABLED);lv_obj_add_event_cb(admin.language.save,save_admin_language,LV_EVENT_SHORT_CLICKED,NULL);
}

static void admin_display_changed(lv_event_t *event)
{
    if (lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN)) return;
    if (admin.generation == 0 || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS || admin.saving ||
        admin.cue_screen != NULL || admin.style.screen || admin.action_picker.screen || admin.colour_staging || admin.sleep.screen || network.screen != NULL || network.leased) return;
    const unsigned value = lv_slider_get_value(admin.slider);
    const unsigned accent_index=lv_dropdown_get_selected(admin.accent);
    if(accent_index>5)return;
    const uint32_t accent=accent_index<5?accent_presets[accent_index]:admin.saved_accent;
    const unsigned home_page = lv_dropdown_get_selected(admin.home);
    admin.activity = lv_tick_get();
    lv_label_set_text_fmt(admin.level, "Screen brightness %u%%", value);
    sync_backlight();
    if (lv_event_get_code(event) == LV_EVENT_VALUE_CHANGED) apply_interface_accent(accent ? accent-1 : PANEL_ORANGE);
    if (value == admin.brightness && accent == admin.saved_accent && home_page == admin.home_page) {
        lv_obj_add_state(admin.save, LV_STATE_DISABLED);
        lv_label_set_text_static(admin.message, "Adjust display settings, then save");
        return;
    }
    if (lv_event_get_code(event) == LV_EVENT_VALUE_CHANGED) {
        lv_obj_clear_state(admin.save, LV_STATE_DISABLED);
        lv_label_set_text_static(admin.message, "Preview only. Save to keep changes.");
        return;
    }
    admin.change.generation = admin.generation;
    admin.change.revision = admin.revision;
    admin.change.brightness = value;
    admin.change.interface_accent = accent;
    admin.change.home_page = home_page;
    admin.change.kind = ADMIN_SAVE_DISPLAY;
    atomic_store(&admin.change.done, false);
    admin.saving = true;
    lv_obj_add_state(admin.slider, LV_STATE_DISABLED);
    lv_obj_add_state(admin.home, LV_STATE_DISABLED);
    lv_obj_add_state(admin.accent, LV_STATE_DISABLED);
    lv_obj_add_state(admin.save, LV_STATE_DISABLED);
    lv_label_set_text_static(admin.message, "Saving display settings");
    if (xTaskCreate(admin_store, "panel-save", 4096, NULL, 2, NULL) != pdPASS) {
        admin.saving = false;
        enable_admin_display_controls();
        lv_obj_clear_state(admin.save, LV_STATE_DISABLED);
        lv_label_set_text_static(admin.message, "Could not start save");
    }
}

static bool admin_sleep_editable(void)
{
    return admin_session_active() && !admin.saving &&
        !factory_reset.screen && !factory_reset.working && !admin.cue_screen && !admin.style.screen && !admin.action_picker.screen && !admin.colour_staging && !network.screen && !network.leased &&
        admin.revision == panel_profile_revision();
}

#ifdef ESP_PLATFORM
typedef struct {uint32_t revision; uint8_t mode;} local_artwork_change_t;

static esp_err_t apply_local_artwork(void *context)
{
    const local_artwork_change_t *change = context;
    return panel_screensaver_save(change->revision, change->mode, SCREENSAVER_KEEP, NULL);
}

static void save_local_artwork(lv_event_t *event)
{
    (void)event;
    if (!admin.sleep.screen || !admin_sleep_editable() || !lv_obj_has_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN)) return;
    admin.activity = lv_tick_get();
    local_artwork_change_t change = {admin.sleep.artwork_revision, lv_dropdown_get_selected(admin.sleep.artwork)};
    const esp_err_t result = profile_auth_apply(admin.generation, apply_local_artwork, &change);
    const screensaver_state_t saved = panel_screensaver_state();
    admin.sleep.artwork_revision = saved.revision;
    lv_dropdown_set_selected(admin.sleep.artwork, saved.has_image ? saved.mode : LV_MIN(saved.mode, SCREENSAVER_BLANK));
    lv_label_set_text_static(admin.sleep.message, result == ESP_OK ? "Screensaver saved." : "Screensaver could not be saved.");
}
#endif

static void admin_sleep_activity(lv_event_t *event)
{
    (void)event;
    if (!admin_sleep_editable()) return;
    admin.activity = lv_tick_get();
    if (admin.sleep.idle) set_button_enabled(admin.sleep.idle, lv_obj_has_state(admin.sleep.enabled, LV_STATE_CHECKED));
}

static void show_sleep_keyboard(lv_event_t *event)
{
    (void)event;
    if (!admin.sleep.screen || !admin_sleep_editable()) return;
    admin.activity = lv_tick_get();
    lv_dropdown_close(admin.sleep.idle);
    lv_obj_add_flag(admin.sleep.idle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.sleep.idle_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.sleep.save, LV_OBJ_FLAG_HIDDEN);
}

static void hide_sleep_keyboard(lv_event_t *event)
{
    (void)event;
    if (!admin.sleep.screen || !admin_sleep_editable()) return;
    admin.activity = lv_tick_get();
    lv_obj_add_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(admin.sleep.idle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(admin.sleep.idle_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(admin.sleep.save, LV_OBJ_FLAG_HIDDEN);
}

static void back_admin_sleep(lv_event_t *event)
{
    (void)event;
    if (admin.saving) return;
    close_admin_sleep();
    show_admin_menu();
}

static void enable_admin_sleep_controls(bool enabled)
{
    set_button_enabled(admin.sleep.enabled, enabled);
    set_button_enabled(admin.sleep.title, enabled);
    set_button_enabled(admin.sleep.idle, enabled && lv_obj_has_state(admin.sleep.enabled, LV_STATE_CHECKED));
    set_button_enabled(admin.sleep.save, enabled);
}

static void save_admin_sleep(lv_event_t *event)
{
    (void)event;
    if (!admin.sleep.screen || !admin_sleep_editable() || !lv_obj_has_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN)) return;
    const char *message = lv_textarea_get_text(admin.sleep.title);
    if (!panel_profile_valid_label(message, PROFILE_WAKE_TITLE_BYTES)) {
        lv_label_set_text_static(admin.sleep.message, "Use 1 to 40 characters. No leading or trailing spaces.");
        return;
    }
    const bool enabled = lv_obj_has_state(admin.sleep.enabled, LV_STATE_CHECKED);
    const unsigned option = lv_dropdown_get_selected(admin.sleep.idle);
    if (option >= sizeof(idle_options) / sizeof(idle_options[0])) return;
    const unsigned idle_minutes = idle_options[option];
    if (enabled == admin.wake_enabled && idle_minutes == admin.idle_minutes && !strcmp(message, admin.wake_message)) {
        back_admin_sleep(NULL);
        return;
    }
    admin.change.kind = ADMIN_SAVE_SLEEP;
    admin.change.generation = admin.generation;
    admin.change.revision = admin.revision;
    admin.change.wake_enabled = enabled;
    admin.change.idle_minutes = idle_minutes;
    strcpy(admin.change.wake_message, message);
    admin.activity = lv_tick_get();
    atomic_store(&admin.change.done, false);
    admin.saving = true;
    enable_admin_sleep_controls(false);
    if (xTaskCreate(admin_store, "panel-sleep", 4096, NULL, 2, NULL) != pdPASS) {
        admin.saving = false;
        enable_admin_sleep_controls(true);
        lv_label_set_text_static(admin.sleep.message, "Could not start save");
    }
}

static void open_admin_sleep(lv_event_t *event)
{
    (void)event;
    if (admin.sleep.screen || admin.language.screen || !admin_sleep_editable()) return;
    admin.activity = lv_tick_get();
    lv_dropdown_close(admin.home);
    lv_dropdown_close(admin.accent);
    admin.sleep.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(admin.sleep.screen);
    lv_obj_set_size(admin.sleep.screen, 480, 480);
    lv_obj_set_style_bg_color(admin.sleep.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.sleep.screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(admin.sleep.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(admin.sleep.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *heading = lv_label_create(admin.sleep.screen);
    lv_label_set_text_static(heading, "Sleep screen");
    lv_obj_set_style_text_font(heading, panel_font(20), 0);
    lv_obj_align(heading, LV_ALIGN_TOP_LEFT, 16, 16);
    admin.sleep.back = menu_button(admin.sleep.screen, "Back", 96, 44);
    panel_header_action(admin.sleep.back);
    lv_obj_add_event_cb(admin.sleep.back, back_admin_sleep, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *enabled = lv_label_create(admin.sleep.screen);
    lv_label_set_text_static(enabled, "Enable automatic sleep");
    lv_obj_set_pos(enabled, 16, 84);
    admin.sleep.enabled = lv_switch_create(admin.sleep.screen);
    lv_obj_set_size(admin.sleep.enabled, 64, 40);
    lv_obj_set_pos(admin.sleep.enabled, 400, 72);
    if (admin.wake_enabled) lv_obj_add_state(admin.sleep.enabled, LV_STATE_CHECKED);
    lv_obj_add_event_cb(admin.sleep.enabled, admin_sleep_activity, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *caption = lv_label_create(admin.sleep.screen);
    lv_label_set_text_static(caption, "Wake message");
    lv_obj_set_pos(caption, 16, 118);
    admin.sleep.title = lv_textarea_create(admin.sleep.screen);
    lv_textarea_set_one_line(admin.sleep.title, true);
    lv_textarea_set_max_length(admin.sleep.title, PROFILE_WAKE_TITLE_BYTES - 1);
    lv_textarea_set_text(admin.sleep.title, admin.wake_message);
    lv_obj_set_size(admin.sleep.title, 448, 44);
    lv_obj_set_pos(admin.sleep.title, 16, 142);
    lv_obj_add_event_cb(admin.sleep.title, admin_sleep_activity, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(admin.sleep.title, show_sleep_keyboard, LV_EVENT_CLICKED, NULL);
#ifdef ESP_PLATFORM
    lv_obj_add_flag(caption, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.sleep.title, LV_OBJ_FLAG_HIDDEN);
#endif
    admin.sleep.message = lv_label_create(admin.sleep.screen);
    lv_obj_set_width(admin.sleep.message, 448);
    lv_obj_set_pos(admin.sleep.message, 16, 198);
    lv_label_set_text_static(admin.sleep.message, "Edits take effect only after Save.");
    admin.sleep.idle_label = lv_label_create(admin.sleep.screen);
    lv_label_set_text_static(admin.sleep.idle_label, "Auto sleep");
    lv_obj_set_pos(admin.sleep.idle_label, 16, 270);
    admin.sleep.idle = lv_dropdown_create(admin.sleep.screen);
    lv_dropdown_set_options_static(admin.sleep.idle, "Never\nAfter 1 minute\nAfter 5 minutes\nAfter 15 minutes");
    lv_obj_set_size(admin.sleep.idle, 280, 44);
    lv_obj_set_pos(admin.sleep.idle, 184, 256);
    for (size_t i = 0; i < sizeof(idle_options) / sizeof(idle_options[0]); ++i) {
        if (idle_options[i] == admin.idle_minutes) lv_dropdown_set_selected(admin.sleep.idle, i);
    }
    set_button_enabled(admin.sleep.idle, admin.wake_enabled);
    lv_obj_add_event_cb(admin.sleep.idle, admin_sleep_activity, LV_EVENT_VALUE_CHANGED, NULL);
#ifdef ESP_PLATFORM
    lv_obj_set_pos(admin.sleep.idle_label, 16, 144);
    lv_obj_set_pos(admin.sleep.idle, 184, 130);
    lv_obj_set_pos(admin.sleep.message, 16, 300);
    lv_obj_t *artwork_caption = lv_label_create(admin.sleep.screen);
    lv_label_set_text_static(artwork_caption, "Screensaver artwork");
    lv_obj_set_pos(artwork_caption, 16, 197);
    const screensaver_state_t artwork = panel_screensaver_state();
    admin.sleep.artwork_revision = artwork.revision;
    admin.sleep.artwork = lv_dropdown_create(admin.sleep.screen);
    char modes[112];
    if (artwork.has_image)
        snprintf(modes, sizeof(modes), "%s\n%s\n%s", panel_translate("Labs default"),
            panel_translate("Blank"), panel_translate("Custom image"));
    else snprintf(modes, sizeof(modes), "%s\n%s", panel_translate("Labs default"), panel_translate("Blank"));
    lv_dropdown_set_options(admin.sleep.artwork, modes);
    lv_dropdown_set_selected(admin.sleep.artwork, artwork.has_image ? artwork.mode : LV_MIN(artwork.mode, SCREENSAVER_BLANK));
    lv_obj_set_size(admin.sleep.artwork, 216, 44);
    lv_obj_set_pos(admin.sleep.artwork, 16, 225);
    lv_obj_add_event_cb(admin.sleep.artwork, admin_sleep_activity, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *save_artwork = menu_button(admin.sleep.screen, "Save screensaver", 216, 44);
    lv_obj_set_pos(save_artwork, 248, 225);
    lv_obj_add_event_cb(save_artwork, save_local_artwork, LV_EVENT_SHORT_CLICKED, NULL);
#endif
    admin.sleep.save = menu_button(admin.sleep.screen, "Save", 216, 48);
    panel_footer_action(admin.sleep.save, true);
    panel_primary(admin.sleep.save);
    lv_obj_add_event_cb(admin.sleep.save, save_admin_sleep, LV_EVENT_SHORT_CLICKED, NULL);
    admin.sleep.keyboard = panel_keyboard_create(admin.sleep.screen,admin.sleep.title,false);
    lv_obj_add_flag(admin.sleep.keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(admin.sleep.keyboard, hide_sleep_keyboard, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(admin.sleep.keyboard, hide_sleep_keyboard, LV_EVENT_CANCEL, NULL);
    lv_obj_add_event_cb(admin.sleep.title, hide_sleep_keyboard, LV_EVENT_READY, NULL);
    enter_page(admin.sleep.screen);
}

static void sync_binding_caption(void)
{
    lv_obj_t *caption = lv_obj_get_child(admin.choose_binding, 0);
    if (admin.binding_draft.mode >= PROFILE_CUE_LIVE && admin.binding_draft.mac[0]) {
        lv_label_set_text_static(caption, admin.binding_draft.mode == PROFILE_CUE_COLOUR ? "Action: Colour" :
            admin.binding_draft.mode == PROFILE_CUE_LIVE ? "Action: Return to Live" : "Action: Blank output");
        return;
    }
    if (!admin.binding_draft.file[0]) {
        lv_label_set_text_static(caption, "Choose scene or playlist");
        return;
    }
    const char *name = admin.binding_draft.file;
    const char *extension = strrchr(name, '.');
    const int length = (int)(extension ? (size_t)(extension - name) : strlen(name));
    char text[PIXLITE_MEDIA_NAME_BYTES + 24];
    snprintf(text, sizeof(text), "Media: %.*s (%s)", length, name, admin.binding_draft.mode == PROFILE_CUE_FILE_LOOP ? "Loop" : "Play once");
    lv_label_set_text(caption, text);
}

static void sync_cue_draft(void)
{
    const unsigned page_index = lv_dropdown_get_selected(admin.cue_page);
    const profile_page_t *page = &admin_snapshot->pages[page_index];
    const unsigned selected = lv_dropdown_get_selected(admin.cue);
    const bool adding = selected == page->cue_count;
    char order[PROFILE_MAX_CUES * 4] = {0};
    size_t used = 0;
    for (size_t i = 0; i < page->cue_count + adding; ++i) {
        const int length = snprintf(order + used, sizeof(order) - used,
                                    "%s%u", i ? "\n" : "", (unsigned)i + 1);
        if (length < 0 || (size_t)length >= sizeof(order) - used) break;
        used += (size_t)length;
    }
    lv_dropdown_set_options(admin.position, order);
    lv_dropdown_set_selected(admin.position, selected);
    lv_dropdown_set_selected(admin.visibility, adding || page->cues[selected].visible ? 0 : 1);
    strcpy(admin.label_draft, adding ? "New cue" : page->cues[selected].label);
    admin.visual_draft = adding ? (profile_cue_visual_t){.accent = 0xF15A2C, .immediate_touch = 1} :
        admin_snapshot->visuals[page_index * PROFILE_MAX_CUES + selected];
    lv_label_set_text(admin.cue_label, admin.label_draft);
    const profile_cue_playback_t *binding = panel_profile_cue_playback(admin_snapshot, page_index, selected);
    admin.binding_draft = binding ? *binding : (profile_cue_playback_t){0};
    admin.colour_draft = binding && binding->mode == PROFILE_CUE_COLOUR ?
        admin_snapshot->colours[page_index * PROFILE_MAX_CUES + selected] : (profile_cue_colour_t){0};
    sync_binding_caption();
    lv_obj_add_state(admin.cue_save, LV_STATE_DISABLED);
    if (adding) lv_obj_add_state(admin.cue_remove, LV_STATE_DISABLED);
    else lv_obj_clear_state(admin.cue_remove, LV_STATE_DISABLED);
    lv_label_set_text_static(admin.cue_message, adding ? "Choose media, then Save cue" :
                            "Changes take effect after Save cue");
}

static void show_cue_choices(unsigned selected)
{
    const profile_page_t *page = &admin_snapshot->pages[lv_dropdown_get_selected(admin.cue_page)];
    char options[PROFILE_MAX_CUES * (PROFILE_LABEL_BYTES + 4) + 64] = {0};
    size_t used = 0;
    for (size_t i = 0; i < page->cue_count; ++i) {
        const int length = snprintf(options + used, sizeof(options) - used, "%s%u. %s",
                                    i ? "\n" : "", (unsigned)i + 1, page->cues[i].label);
        if (length < 0 || (size_t)length >= sizeof(options) - used) break;
        used += (size_t)length;
    }
    if (page->cue_count < PROFILE_MAX_CUES) {
        snprintf(options + used, sizeof(options) - used, "%s%s", used ? "\n" : "", panel_translate("Add cue"));
    }
    if(page->cue_count<PROFILE_MAX_CUES)lv_obj_clear_state(admin.cue_add,LV_STATE_DISABLED);
    else lv_obj_add_state(admin.cue_add,LV_STATE_DISABLED);
    lv_dropdown_set_options(admin.cue, options);
    lv_dropdown_set_selected(admin.cue, selected);
    lv_obj_clear_state(admin.cue_page, LV_STATE_DISABLED);
    lv_obj_t *fields[] = {admin.cue, admin.position, admin.visibility, admin.rename, admin.choose_binding, admin.appearance};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        lv_obj_clear_state(fields[i], LV_STATE_DISABLED);
    }
    sync_cue_draft();
}

static void submit_cue_change(void)
{
    admin.change.generation = admin.generation;
    admin.change.revision = admin.revision;
    atomic_store(&admin.change.done, false);
    admin.saving = true;
    lv_obj_t *fields[] = {admin.cue_page, admin.cue, admin.position, admin.visibility, admin.rename,
                          admin.choose_binding, admin.cue_remove, admin.cue_add, admin.appearance};
    const bool save_disabled = lv_obj_has_state(admin.cue_save, LV_STATE_DISABLED);
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) lv_obj_add_state(fields[i], LV_STATE_DISABLED);
    lv_obj_add_state(admin.cue_save, LV_STATE_DISABLED);
    lv_label_set_text_static(admin.cue_message, admin.change.kind == ADMIN_REMOVE_CUE ? "Removing cue" : "Saving cue");
    if (xTaskCreate(admin_store, "panel-save", 4096, NULL, 2, NULL) != pdPASS) {
        admin.saving = false;
        for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) lv_obj_clear_state(fields[i], LV_STATE_DISABLED);
        if (lv_dropdown_get_selected(admin.cue) >= admin_snapshot->pages[admin.change.page].cue_count) {
            lv_obj_add_state(admin.cue_remove, LV_STATE_DISABLED);
        }
        if (!save_disabled) lv_obj_clear_state(admin.cue_save, LV_STATE_DISABLED);
        lv_label_set_text_static(admin.cue_message, "Could not start save");
    }
}

static bool admin_cue_editable(void)
{
    return admin.cue_screen != NULL && !admin.saving && admin.generation != 0 &&
        admin.generation == profile_auth_generation() && lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS &&
        admin_snapshot->revision == admin.revision && admin.label_screen == NULL && admin.style.screen == NULL && !admin_media_open() &&
        !admin.colour_staging && network.screen == NULL && !network.leased;
}

static void add_admin_cue(lv_event_t *event)
{
    (void)event;
    if (!admin_cue_editable() || admin.removal.screen || admin.revision != panel_profile_revision()) return;
    const unsigned page = lv_dropdown_get_selected(admin.cue_page);
    const unsigned count = admin_snapshot->pages[page].cue_count;
    if (count >= PROFILE_MAX_CUES) return;
    admin.activity = lv_tick_get();
    lv_dropdown_set_selected(admin.cue, count);
    sync_cue_draft();
}

static void admin_cue_changed(lv_event_t *event)
{
    if (!admin_cue_editable() || admin.removal.screen != NULL) return;
    admin.activity = lv_tick_get();
    lv_obj_t *target = lv_event_get_target(event);
    if (target == admin.cue_page) { show_cue_choices(0); return; }
    if (target == admin.cue) { sync_cue_draft(); return; }
    const unsigned page_index = lv_dropdown_get_selected(admin.cue_page);
    const profile_page_t *page = &admin_snapshot->pages[page_index];
    const unsigned cue_index = lv_dropdown_get_selected(admin.cue);
    const bool adding = cue_index == page->cue_count;
    const unsigned position = lv_dropdown_get_selected(admin.position);
    const bool visible = lv_dropdown_get_selected(admin.visibility) == 0;
    const char *label = admin.label_draft;
    const profile_cue_playback_t *binding = panel_profile_cue_playback(admin_snapshot, page_index, cue_index);
    const bool change_binding = admin.binding_draft.mac[0] &&
        (admin.binding_draft.mode >= PROFILE_CUE_LIVE || admin.binding_draft.file[0]) &&
        (!binding || strcmp(binding->mac, admin.binding_draft.mac) ||
         strcmp(binding->file, admin.binding_draft.file) || binding->mode != admin.binding_draft.mode ||
         memcmp(&admin.colour_draft, &admin_snapshot->colours[page_index * PROFILE_MAX_CUES + cue_index], sizeof(admin.colour_draft)));
    const bool change_visual = cue_index < page->cue_count && memcmp(&admin.visual_draft,
        &admin_snapshot->visuals[page_index * PROFILE_MAX_CUES + cue_index], sizeof(admin.visual_draft)) != 0;
    if (cue_index > page->cue_count || position >= page->cue_count + adding ||
        (adding && (page->cue_count == PROFILE_MAX_CUES || !change_binding)) ||
        !panel_profile_valid_label(label, PROFILE_LABEL_BYTES) ||
        (admin.binding_draft.mode == PROFILE_CUE_COLOUR && !panel_profile_valid_colour(&admin.colour_draft)) ||
        (!adding && !change_binding && !change_visual && position == cue_index && visible == (page->cues[cue_index].visible != 0) &&
         strcmp(label, page->cues[cue_index].label) == 0)) {
        lv_obj_add_state(admin.cue_save, LV_STATE_DISABLED);
        return;
    }
    if (target != admin.cue_save) { lv_obj_clear_state(admin.cue_save, LV_STATE_DISABLED); return; }
    admin.change.kind = ADMIN_SAVE_CUE;
    admin.change.page = page_index;
    admin.change.cue = cue_index;
    admin.change.position = position;
    admin.change.visible = visible;
    strcpy(admin.change.label, label);
    admin.change.change_binding = change_binding;
    admin.change.binding = admin.binding_draft;
    admin.change.colour = admin.colour_draft;
    admin.change.visual = admin.visual_draft;
    submit_cue_change();
}

static void close_cue_removal(void)
{
    if (admin.removal.screen == NULL) return;
    wait_for_pointer_release();
    lv_obj_del(admin.removal.screen);
    admin.removal.screen = NULL;
}

static void cancel_cue_removal(lv_event_t *event)
{
    (void)event;
    close_cue_removal();
}

static void confirm_cue_removal(lv_event_t *event)
{
    (void)event;
    if (admin.removal.screen == NULL || !admin_cue_editable()) return;
    if (lv_tick_elaps(admin.removal.opened) >= CUE_REMOVAL_MS) {
        close_cue_removal();
        lv_label_set_text_static(admin.cue_message, "Remove confirmation expired");
        return;
    }
    const unsigned page = admin.removal.page;
    const unsigned cue = admin.removal.cue;
    close_cue_removal();
    if (panel_profile_revision() != admin.revision) {
        lv_label_set_text_static(admin.cue_message, "Profile changed. Reopen Admin settings.");
        return;
    }
    admin.activity = lv_tick_get();
    admin.change.kind = ADMIN_REMOVE_CUE;
    admin.change.page = page;
    admin.change.cue = cue;
    submit_cue_change();
}

static void open_cue_removal(lv_event_t *event)
{
    (void)event;
    if (!admin_cue_editable() || admin.removal.screen != NULL ||
        lv_obj_has_state(admin.cue_remove, LV_STATE_DISABLED)) return;
    if (panel_profile_revision() != admin.revision) {
        lv_label_set_text_static(admin.cue_message, "Profile changed. Reopen Admin settings.");
        return;
    }
    const unsigned page_index = lv_dropdown_get_selected(admin.cue_page);
    const unsigned cue_index = lv_dropdown_get_selected(admin.cue);
    const profile_page_t *page = &admin_snapshot->pages[page_index];
    if (cue_index >= page->cue_count) return;
    admin.removal.page = page_index;
    admin.removal.cue = cue_index;
    admin.removal.opened = admin.activity = lv_tick_get();
    admin.removal.screen = lv_obj_create(admin.cue_screen);
    lv_obj_remove_style_all(admin.removal.screen);
    lv_obj_set_size(admin.removal.screen, 480, 480);
    lv_obj_set_style_bg_color(admin.removal.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.removal.screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(admin.removal.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(admin.removal.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(admin.removal.screen);
    lv_label_set_text_static(title, "Remove saved cue?");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 76);
    lv_obj_t *detail = lv_label_create(admin.removal.screen);
    lv_obj_set_width(detail, 416);
    lv_obj_set_style_text_align(detail, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_text_fmt(detail, "%s\n%s\n\nThe controller's media and output will stay as they are.",
                          page->name, page->cues[cue_index].label);
    lv_obj_align(detail, LV_ALIGN_TOP_MID, 0, 140);
    lv_obj_t *cancel = menu_button(admin.removal.screen, "Cancel", 184, 48);
    panel_footer_action(cancel, false);
    lv_obj_add_event_cb(cancel, cancel_cue_removal, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *confirm = menu_button(admin.removal.screen, "Remove cue", 184, 48);
    panel_footer_action(confirm, true);
    panel_primary(confirm);
    lv_obj_add_event_cb(confirm, confirm_cue_removal, LV_EVENT_SHORT_CLICKED, NULL);
}

static void finish_cue_label(lv_event_t *event)
{
    if (admin.label_screen == NULL || !admin.generation || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
    admin.activity = lv_tick_get();
    if (lv_event_get_code(event) == LV_EVENT_READY) {
        const char *label = lv_textarea_get_text(admin.label_input);
        if (!panel_profile_valid_label(label, PROFILE_LABEL_BYTES)) {
            lv_label_set_text_static(admin.label_message, "Use 1 to 24 characters without spaces at either end.");
            return;
        }
        strcpy(admin.label_draft, label);
        lv_label_set_text(admin.cue_label, admin.label_draft);
    }
    lv_obj_del(admin.label_screen);
    admin.label_screen = NULL;
    lv_event_send(admin.rename, LV_EVENT_VALUE_CHANGED, NULL);
}

static void cue_label_activity(lv_event_t *event)
{
    (void)event;
    if (admin.generation == profile_auth_generation() && admin.generation != 0 &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS) admin.activity = lv_tick_get();
}

static void open_cue_label(lv_event_t *event)
{
    (void)event;
    if (!admin_cue_editable() || admin.removal.screen != NULL ||
        lv_obj_has_state(admin.rename, LV_STATE_DISABLED)) return;
    admin.activity = lv_tick_get();
    admin.label_screen = lv_obj_create(admin.cue_screen);
    lv_obj_remove_style_all(admin.label_screen);
    lv_obj_set_size(admin.label_screen, 480, 480);
    lv_obj_set_style_bg_color(admin.label_screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.label_screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(admin.label_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(admin.label_screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(admin.label_screen);
    lv_label_set_text_static(title, "Cue label");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    admin.label_input = lv_textarea_create(admin.label_screen);
    lv_textarea_set_one_line(admin.label_input, true);
    lv_textarea_set_max_length(admin.label_input, PROFILE_LABEL_BYTES - 1);
    lv_textarea_set_text(admin.label_input, admin.label_draft);
    lv_obj_set_size(admin.label_input, 448, 52);
    lv_obj_align(admin.label_input, LV_ALIGN_TOP_MID, 0, PANEL_INPUT_TOP);
    lv_obj_add_event_cb(admin.label_input, cue_label_activity, LV_EVENT_VALUE_CHANGED, NULL);
    admin.label_message = lv_label_create(admin.label_screen);
    lv_obj_set_width(admin.label_message, 448);
    lv_obj_align(admin.label_message, LV_ALIGN_TOP_MID, 0, 154);
    lv_label_set_text_static(admin.label_message, "Use the checkmark to keep this label in the draft.");
    admin.keyboard = panel_keyboard_create(admin.label_screen,admin.label_input,false);
    lv_obj_add_event_cb(admin.keyboard, finish_cue_label, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(admin.keyboard, finish_cue_label, LV_EVENT_CANCEL, NULL);
    lv_obj_add_event_cb(admin.label_input, finish_cue_label, LV_EVENT_READY, NULL);
}

static void open_admin_cues(lv_event_t *event)
{
    (void)event;
    if (factory_reset.screen || factory_reset.working || admin.language.screen) return;
    if (!admin.generation || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS || admin.saving ||
        admin.cue_screen != NULL || admin.style.screen != NULL || admin.action_picker.screen || admin.colour_staging || admin.sleep.screen || network.screen != NULL || network.leased || !admin_snapshot->controller_count) return;
    if (admin_snapshot->revision != admin.revision || panel_profile_revision() != admin.revision) {
        lv_label_set_text_static(admin.message, "Profile changed. Reopen Admin settings.");
        return;
    }
    lv_dropdown_close(admin.home);
    lv_dropdown_close(admin.accent);
    draw_admin_cues();
    lv_dropdown_set_options(admin.cue_page, lv_dropdown_get_options(admin.home));
    lv_dropdown_set_selected(admin.cue_page, admin.home_page);
    show_cue_choices(0);
    admin.activity = lv_tick_get();
    lv_obj_clear_flag(admin.cue_screen, LV_OBJ_FLAG_HIDDEN);
    enter_page(admin.cue_screen);
}

static void close_admin_cues(lv_event_t *event)
{
    (void)event;
    if (admin.saving || admin.removal.screen != NULL) return;
    destroy_admin_cues();
    show_admin_menu();
}

static profile_cue_visual_t cue_style_selection(void)
{
    const unsigned selected = lv_dropdown_get_selected(admin.style.accent);
    return (profile_cue_visual_t){.icon = lv_dropdown_get_selected(admin.style.icon), .fixed = selected != 0,
        .accent = selected == 3 ? admin.style.saved_accent : selected == 2 ? 0xE8E8E8 : 0xF15A2C};
}

static void cue_style_changed(lv_event_t *event)
{
    (void)event;
    if (!admin.style.screen || !admin.generation || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS || admin.revision != panel_profile_revision()) return;
    admin.activity = lv_tick_get();
    const profile_cue_visual_t visual = cue_style_selection();
    lv_img_set_src(admin.style.image, cue_icon(panel_profile_icon(visual.icon)));
    lv_obj_set_style_border_color(admin.style.preview, lv_color_hex(visual.accent), 0);
}

static void restore_cue_editor(unsigned page, unsigned cue, unsigned position, unsigned visibility)
{
    const profile_cue_visual_t visual = admin.visual_draft;
    const profile_cue_playback_t binding = admin.binding_draft;
    const profile_cue_colour_t colour = admin.colour_draft;
    char label[PROFILE_LABEL_BYTES];
    strcpy(label, admin.label_draft);
    open_admin_cues(NULL);
    if (!admin.cue_screen) return;
    lv_dropdown_set_selected(admin.cue_page, page);
    show_cue_choices(cue);
    lv_dropdown_set_selected(admin.position, position);
    lv_dropdown_set_selected(admin.visibility, visibility);
    strcpy(admin.label_draft, label);
    lv_label_set_text(admin.cue_label, label);
    admin.binding_draft = binding;
    admin.colour_draft = colour;
    admin.visual_draft = visual;
    sync_binding_caption();
    lv_event_send(admin.appearance, LV_EVENT_VALUE_CHANGED, NULL);
}

static void finish_cue_style(lv_event_t *event)
{
    if (!admin.style.screen) return;
    const bool authorized = !admin.saving && !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) &&
        admin.generation && admin.generation == profile_auth_generation() &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS;
    if (authorized && lv_event_get_user_data(event)) admin.visual_draft = cue_style_selection();
    wait_for_pointer_release();
    lv_dropdown_close(admin.style.icon);
    lv_dropdown_close(admin.style.accent);
    lv_obj_del(admin.style.screen);
    admin.style.screen = NULL;
    if (authorized) restore_cue_editor(admin.style.page, admin.style.cue, admin.style.position, admin.style.visibility);
}

static void cue_action_changed(lv_event_t *event)
{
    (void)event;
    if (!admin.action_picker.screen || !admin.generation || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS || admin.revision != panel_profile_revision()) return;
    admin.activity = lv_tick_get();
    lv_label_set_text_static(lv_obj_get_child(admin.action_picker.next, 0),
        lv_dropdown_get_selected(admin.action_picker.kind) == 3 ? "Choose colour" :
        lv_dropdown_get_selected(admin.action_picker.kind) ? "Use action" : "Choose media");
}

static bool cue_colour_allowed(void)
{
    return admin.colour_staging && admin.surface && !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) &&
        !admin.saving && !network.screen && !network.leased && admin.generation &&
        admin.generation == profile_auth_generation() && lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS &&
        admin.revision == panel_profile_revision();
}

static bool cue_colour_busy(void)
{
    return admin.saving || network.leased || cue_playback.pending || cue_playback.running;
}

static void cancel_cue_colour(void)
{
    const bool authorized = cue_colour_allowed();
    admin.colour_staging = false;
    if (authorized) restore_cue_editor(admin.action_picker.page, admin.action_picker.cue,
        admin.action_picker.position, admin.action_picker.visibility);
}

static void stage_cue_colour(const profile_controller_t *controller, const pixlite_colour_selection_t *selection)
{
    if (!cue_colour_allowed() || cue_colour_busy() || !selection) return;
    size_t index = 0;
    while (index < admin_snapshot->controller_count && strcmp(admin_snapshot->controllers[index].mac, controller->mac)) ++index;
    if (index == admin_snapshot->controller_count) return;
    profile_cue_colour_t colour = {.channels = selection->layout.channels, .bits = selection->colour_16bit ? 16 : 0, .rgb_level = selection->rgb_level};
    if (strlen(selection->layout.pixel_type) >= sizeof(colour.pixel_type)) return;
    strcpy(colour.pixel_type, selection->layout.pixel_type);
    for (size_t i = 0; i < 5; ++i) {
        if (selection->values[i] > panel_colour_max(colour.bits)) return;
        colour.values[i] = selection->values[i];
    }
    if (colour.channels == 5 && admin_snapshot->white_orders[index] != PROFILE_WHITE_UNASSIGNED) {
        colour.white_mode = PROFILE_COLOUR_WARM_COOL;
        if (admin_snapshot->white_orders[index] == PROFILE_WHITE_COOL_WARM) {
            colour.values[3] = selection->values[4];
            colour.values[4] = selection->values[3];
        }
    }
    if (!panel_profile_valid_colour(&colour)) return;
    admin.binding_draft = (profile_cue_playback_t){.mode = PROFILE_CUE_COLOUR};
    strcpy(admin.binding_draft.mac, controller->mac);
    admin.colour_draft = colour;
    admin.activity = lv_tick_get();
    wait_for_pointer_release();
    panel_colour_ui_close();
    cancel_cue_colour();
}

static void open_cue_colour(size_t target)
{
    if (target >= admin_snapshot->controller_count) return;
    admin.colour_staging = true;
    const char *mac = admin_snapshot->controllers[target].mac;
    const panel_colour_ui_ops_t ops = {.can_act = cue_colour_allowed, .busy = cue_colour_busy,
        .offer = stage_cue_colour, .button = menu_button, .primary = panel_primary, .background = PANEL_BACKGROUND, .text = PANEL_TEXT,
        .accent = interface_accent, .line = PANEL_LINE, .selection_only = true, .selected_mac = mac,
        .initial = admin.binding_draft.mode == PROFILE_CUE_COLOUR && !strcmp(admin.binding_draft.mac, mac) ? &admin.colour_draft : NULL,
        .cancel = cancel_cue_colour, .navigation = colour_navigation};
    release_cue_widgets();
    panel_colour_ui_open(admin.surface, admin_snapshot, &ops);
    colour_navigation();
    if (!panel_colour_ui_is_open()) cancel_cue_colour();
}

static void finish_cue_action(lv_event_t *event)
{
    if (!admin.action_picker.screen) return;
    const bool authorized = !admin.saving && !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) &&
        admin.generation && admin.generation == profile_auth_generation() &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS && admin.revision == panel_profile_revision();
    const unsigned kind = lv_dropdown_get_selected(admin.action_picker.kind);
    const unsigned target = lv_dropdown_get_selected(admin.action_picker.controller);
    const bool use = authorized && lv_event_get_user_data(event) && kind <= 3 && target < admin_snapshot->controller_count;
    if (use && (kind == 1 || kind == 2)) {
        admin.binding_draft = (profile_cue_playback_t){.mode = kind == 1 ? PROFILE_CUE_LIVE : PROFILE_CUE_BLANK};
        strcpy(admin.binding_draft.mac, admin_snapshot->controllers[target].mac);
        admin.colour_draft = (profile_cue_colour_t){0};
    }
    wait_for_pointer_release();
    lv_dropdown_close(admin.action_picker.kind);
    lv_dropdown_close(admin.action_picker.controller);
    lv_obj_del(admin.action_picker.screen);
    admin.action_picker.screen = NULL;
    if (!authorized) return;
    admin.activity = lv_tick_get();
    if (use && kind == 3) { open_cue_colour(target); return; }
    restore_cue_editor(admin.action_picker.page, admin.action_picker.cue, admin.action_picker.position, admin.action_picker.visibility);
    if (use && !kind && admin.cue_screen) open_cue_media_picker(target);
}

static void open_cue_binding(lv_event_t *event)
{
    (void)event;
    if (!admin_cue_editable() || admin.removal.screen || admin.revision != panel_profile_revision()) return;
    admin.activity = lv_tick_get();
    admin.action_picker.page = lv_dropdown_get_selected(admin.cue_page);
    admin.action_picker.cue = lv_dropdown_get_selected(admin.cue);
    admin.action_picker.position = lv_dropdown_get_selected(admin.position);
    admin.action_picker.visibility = lv_dropdown_get_selected(admin.visibility);
    wait_for_pointer_release();
    destroy_admin_cues();
    lv_obj_t *sheet = lv_obj_create(admin.surface);
    admin.action_picker.screen = sheet;
    lv_obj_remove_style_all(sheet);
    lv_obj_set_size(sheet, 480, 480);
    lv_obj_set_style_bg_color(sheet, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_clear_flag(sheet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(sheet);
    lv_label_set_text_static(title, "Cue action");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_set_pos(title, 16, 16);
    const char *labels[] = {"Action", "Controller"};
    lv_obj_t **fields[] = {&admin.action_picker.kind, &admin.action_picker.controller};
    for (size_t i = 0; i < 2; ++i) {
        lv_obj_t *label = lv_label_create(sheet);
        lv_label_set_text_static(label, labels[i]);
        lv_obj_set_pos(label, 16, 82 + 94 * i);
        *fields[i] = lv_dropdown_create(sheet);
        lv_obj_set_size(*fields[i], 448, 44);
        lv_obj_set_pos(*fields[i], 16, 110 + 94 * i);
        lv_obj_add_event_cb(*fields[i], cue_action_changed, LV_EVENT_VALUE_CHANGED, NULL);
    }
    lv_dropdown_set_options_static(admin.action_picker.kind, "Scene or playlist\nReturn to Live\nBlank output\nColour");
    lv_dropdown_set_selected(admin.action_picker.kind, admin.binding_draft.mode >= PROFILE_CUE_LIVE ?
        admin.binding_draft.mode - PROFILE_CUE_LIVE + 1 : 0);
    char options[PROFILE_MAX_CONTROLLERS * 88] = {0};
    size_t used = 0, selected = 0;
    for (size_t i = 0; i < admin_snapshot->controller_count; ++i) {
        const profile_controller_t *controller = &admin_snapshot->controllers[i];
        const int count = snprintf(options + used, sizeof(options) - used, "%s%.24s (%s)", i ? "\n" : "", controller->model, controller->ip);
        if (count < 0 || (size_t)count >= sizeof(options) - used) break;
        used += count;
        if (!strcmp(controller->mac, admin.binding_draft.mac)) selected = i;
    }
    lv_dropdown_set_options(admin.action_picker.controller, options);
    lv_dropdown_set_selected(admin.action_picker.controller, selected);
    lv_obj_t *note = lv_label_create(sheet);
    lv_obj_set_width(note, 448);
    lv_obj_set_pos(note, 16, 280);
    lv_label_set_text_static(note, "Choose media or an action, then Save cue.");
    lv_obj_t *cancel = menu_button(sheet, "Cancel", 184, 48);
    panel_footer_action(cancel, false);
    lv_obj_add_event_cb(cancel, finish_cue_action, LV_EVENT_SHORT_CLICKED, NULL);
    admin.action_picker.next = menu_button(sheet, "Choose media", 184, 48);
    panel_footer_action(admin.action_picker.next, true);
    panel_primary(admin.action_picker.next);
    lv_obj_add_event_cb(admin.action_picker.next, finish_cue_action, LV_EVENT_SHORT_CLICKED, "Use");
    cue_action_changed(NULL);
    enter_page(sheet);
}

static void open_cue_style(lv_event_t *event)
{
    (void)event;
    if (!admin_cue_editable() || admin.removal.screen) return;
    admin.activity = lv_tick_get();
    wait_for_pointer_release();
    admin.style.page = lv_dropdown_get_selected(admin.cue_page);
    admin.style.cue = lv_dropdown_get_selected(admin.cue);
    admin.style.position = lv_dropdown_get_selected(admin.position);
    admin.style.visibility = lv_dropdown_get_selected(admin.visibility);
    destroy_admin_cues();
    admin.style.saved_accent = admin.visual_draft.accent;
    admin.style.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(admin.style.screen);
    lv_obj_set_size(admin.style.screen, 480, 480);
    lv_obj_set_style_bg_color(admin.style.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.style.screen, LV_OPA_COVER, 0);
    lv_obj_add_flag(admin.style.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(admin.style.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *heading = lv_label_create(admin.style.screen);
    lv_label_set_text_static(heading, "Cue appearance");
    lv_obj_set_style_text_font(heading, panel_font(20), 0);
    lv_obj_align(heading, LV_ALIGN_TOP_LEFT, 16, 16);
    const char *names[] = {"Icon", "Accent"};
    lv_obj_t **fields[] = {&admin.style.icon, &admin.style.accent};
    for (size_t i = 0; i < 2; ++i) {
        lv_obj_t *label = lv_label_create(admin.style.screen);
        lv_label_set_text_static(label, names[i]);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 16, 85 + 94 * i);
        *fields[i] = lv_dropdown_create(admin.style.screen);
        lv_obj_set_size(*fields[i], 448, 44);
        lv_obj_align(*fields[i], LV_ALIGN_TOP_LEFT, 16, 113 + 94 * i);
        lv_obj_add_event_cb(*fields[i], cue_style_changed, LV_EVENT_VALUE_CHANGED, NULL);
    }
    lv_dropdown_set_options_static(admin.style.icon, "Play\nPlaylist\nSquare\nArrow\nGrid\nDevices\nSliders\nSettings");
    lv_dropdown_set_selected(admin.style.icon, admin.visual_draft.icon); fflush(stdout);
    char accents[100];
    const bool custom = admin.visual_draft.fixed && admin.visual_draft.accent != 0xF15A2C && admin.visual_draft.accent != 0xE8E8E8;
    snprintf(accents, sizeof(accents), "Theme accent\nAdvatek orange\nNeutral%s", custom ? "\nSaved colour" : "");
    panel_dropdown_static(admin.style.accent, accents);
    lv_dropdown_set_selected(admin.style.accent, !admin.visual_draft.fixed ? 0 :
        custom ? 3 : admin.visual_draft.accent == 0xE8E8E8 ? 2 : 1);
    admin.style.preview = panel_button(admin.style.screen, 448, 76);
    lv_obj_align(admin.style.preview, LV_ALIGN_TOP_LEFT, 16, 280);
    lv_obj_clear_flag(admin.style.preview, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(admin.style.preview, 2, 0);
    admin.style.image = panel_image(admin.style.preview, cue_icon(panel_profile_icon(admin.visual_draft.icon)), PANEL_TEXT);
    lv_obj_align(admin.style.image, LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_t *caption = lv_label_create(admin.style.preview);
    lv_label_set_text(caption, admin.label_draft);
    lv_obj_set_width(caption, 362);
    lv_label_set_long_mode(caption, LV_LABEL_LONG_DOT);
    lv_obj_align(caption, LV_ALIGN_LEFT_MID, 54, 0);
    lv_obj_t *note = lv_label_create(admin.style.screen);
    lv_label_set_text_static(note, "Choose Use style, then Save cue");
    lv_obj_align(note, LV_ALIGN_TOP_MID, 0, 369);
    lv_obj_t *back = menu_button(admin.style.screen, "Cancel", 180, 48);
    panel_footer_action(back, false);
    lv_obj_add_event_cb(back, finish_cue_style, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *use = menu_button(admin.style.screen, "Use style", 180, 48);
    panel_footer_action(use, true);
    panel_primary(use);
    lv_obj_add_event_cb(use, finish_cue_style, LV_EVENT_SHORT_CLICKED, "Use");
    cue_style_changed(NULL);
}

static void admin_verify(void *context)
{
    (void)context;
    admin.attempt.result = profile_local_auth_attempt(admin.attempt.code, admin.attempt.length, &admin.attempt.generation);
    mbedtls_platform_zeroize(admin.attempt.code, sizeof(admin.attempt.code));
    atomic_store(&admin.attempt.done, true);
    vTaskDelete(NULL);
}

static void admin_poll(lv_timer_t *timer)
{
    (void)timer;
    if (factory_reset.working) {
        if (!atomic_load(&factory_reset.done) || factory_reset.restarted || factory_reset.reported) return;
        if (!factory_reset.quiesced) {
            panel_network_release();
            factory_reset.working = false;
            close_factory_reset();
            show_admin_menu();
            return;
        }
        if (factory_reset.result == ESP_OK) {
            lv_label_set_text_static(factory_reset.message, "Reset requested. Restarting panel.");
            restart_after_reset(NULL);
        } else {
            factory_reset.reported = true;
            lv_label_set_text_static(factory_reset.message, "Reset request uncertain. Restart to reconcile.");
            lv_checkbox_set_text(factory_reset.acknowledge, "Restart before using the panel again");
            lv_obj_remove_event_cb(factory_reset.confirm, confirm_factory_reset);
            lv_label_set_text_static(lv_obj_get_child(factory_reset.confirm, 0), "Restart panel");
            lv_obj_add_event_cb(factory_reset.confirm, restart_after_reset, LV_EVENT_SHORT_CLICKED, NULL);
            lv_obj_clear_state(factory_reset.confirm, LV_STATE_DISABLED);
        }
        return;
    }
    if (factory_reset.screen && (lv_tick_elaps(factory_reset.opened) >= CUE_REMOVAL_MS || !reset_authorized())) {
        close_factory_reset();
        show_admin_menu();
        lv_label_set_text_static(admin.message, "Reset cancelled. Reopen to confirm.");
    }
    poll_network();
    poll_adar_ui();
    if (admin.removal.screen != NULL && lv_tick_elaps(admin.removal.opened) >= CUE_REMOVAL_MS) {
        close_cue_removal();
        lv_label_set_text_static(admin.cue_message, "Remove confirmation expired");
    }
    if (admin.saving && atomic_load(&admin.change.done)) {
        admin.saving = false;
        if (admin.change.kind == ADMIN_ADD_PIXLITE) {
            finish_admin_pixlite_save();
        } else if (admin.generation != 0 && admin.generation == profile_auth_generation()) {
            if (admin.change.result == ESP_OK) {
                admin.revision = admin.change.revision + 1;
                panel_profile_snapshot(admin_snapshot);
                if (admin.change.kind == ADMIN_SAVE_LANGUAGE) {
                    close_admin_language();
                    panel_language_apply(admin.change.language);
                    admin.revision = admin_snapshot->revision;
                    show_admin_menu();
                } else if (admin.change.kind == ADMIN_SAVE_SLEEP) {
                    admin.wake_enabled = admin.change.wake_enabled;
                    admin.idle_minutes = admin.change.idle_minutes;
                    strcpy(admin.wake_message, admin.change.wake_message);
                    close_admin_sleep();
                    show_admin_menu();
                } else if (admin.change.kind != ADMIN_SAVE_DISPLAY) {
                    if (admin_snapshot->revision == admin.revision) {
                        const bool removed = admin.change.kind == ADMIN_REMOVE_CUE;
                        const unsigned count = admin_snapshot->pages[admin.change.page].cue_count;
                        unsigned selected = removed ? admin.change.cue : admin.change.position;
                        if (selected >= count) selected = count ? count - 1 : 0;
                        show_cue_choices(selected);
                        lv_label_set_text_static(admin.cue_message, removed ? "Cue removed" : "Cue saved");
                    } else {
                        lv_label_set_text_static(admin.cue_message, "Profile changed. Reopen Admin settings.");
                    }
                } else {
                    admin.brightness = admin.change.brightness;
                    admin.saved_accent = admin.change.interface_accent;
                    admin.home_page = admin.change.home_page;
                    admin_display_controls();
                    lv_label_set_text_static(admin.message, "Display settings saved");
                }
            } else {
                lv_obj_t *message = admin.message;
                if (admin.change.kind == ADMIN_SAVE_DISPLAY) {
                    enable_admin_display_controls();
                    lv_obj_clear_state(admin.save, LV_STATE_DISABLED);
                } else if (admin.change.kind == ADMIN_SAVE_SLEEP) {
                    enable_admin_sleep_controls(true);
                    message = admin.sleep.message;
                } else if (admin.change.kind == ADMIN_SAVE_LANGUAGE) {
                    message = admin.language.message;
                } else {
                    message = admin.cue_message;
                }
                lv_label_set_text_static(message,
                    admin.change.result == ESP_ERR_INVALID_VERSION
                    ? "Profile changed. Reopen Admin settings." : admin.change.result == ESP_ERR_NOT_SUPPORTED
                    ? "Update recovery firmware first." : "Could not save. Reopen Admin settings.");
            }
        }
    }
    if (admin.verifying && atomic_load(&admin.attempt.done)) {
        admin.verifying = false;
        if (admin.waiting) {
            admin.waiting = false;
            const profile_auth_result_t result = admin.attempt.result;
            if (result == PROFILE_AUTH_ACCEPTED && admin.attempt.generation == profile_auth_generation()) {
                admin.generation = admin.attempt.generation;
                admin.activity = lv_tick_get();
                lv_label_set_text_static(admin.pin, "Administrator signed in");
                panel_profile_snapshot(admin_snapshot);
                admin.revision = admin_snapshot->revision;
                admin.brightness = admin_snapshot->brightness;
                admin.saved_accent = admin_snapshot->interface_accent;
                admin.home_page = admin_snapshot->home_page;
                admin.idle_minutes = admin_snapshot->idle_minutes;
                admin.wake_enabled = admin_snapshot->wake_enabled;
                strcpy(admin.wake_message, admin_snapshot->wake_title);
                char pages[PROFILE_MAX_PAGES * (PROFILE_LABEL_BYTES + 4)] = {0};
                size_t used = 0;
                for (size_t i = 0; i < admin_snapshot->page_count; ++i) {
                    const int length = snprintf(pages + used, sizeof(pages) - used, "%s%u. %s",
                        i ? "\n" : "", (unsigned)i + 1, admin_snapshot->pages[i].name);
                    if (length < 0 || (size_t)length >= sizeof(pages) - used) break;
                    used += (size_t)length;
                }
                lv_dropdown_set_options(admin.home, pages);
                lv_obj_add_flag(admin.pin, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(admin.keys, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clean(admin.keys);
                if (admin.discover_after_sign_in) {
                    admin.discover_after_sign_in = false;
                    open_admin_pixlites(NULL);
                    if (admin_pixlites.screen) scan_admin_pixlites(NULL);
                }
                if (!admin_pixlites.screen) show_admin_menu();
            } else {
                lv_label_set_text_static(admin.message, result == PROFILE_AUTH_COOLDOWN ? "Wait 30 seconds before trying again" :
                    result == PROFILE_AUTH_UNAVAILABLE ? "Administrator access unavailable" : "Passcode refused");
            }
        }
    }
    if (!admin.saving && (admin.sleep.screen || admin.action_picker.screen || admin.colour_staging) &&
        admin.revision != panel_profile_revision()) {
        if (admin.sleep.screen) close_admin_sleep();
        else destroy_admin_cues();
        show_admin_menu();
        lv_label_set_text_static(admin.message, "Profile changed. Reopen Admin settings.");
    }
    if (!lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) &&
        (lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS ||
         (admin.generation != 0 && admin.generation != profile_auth_generation()))) close_admin();
}

static void admin_key(lv_event_t *event)
{
    if (factory_reset.screen || factory_reset.working || admin.language.screen) return;
    const char *key = lv_event_get_user_data(event);
    if (strcmp(key, "Back") == 0) {
        if (admin.cue_screen || admin.style.screen || admin.action_picker.screen || admin.colour_staging ||
            admin.sleep.screen || admin.removal.screen || network.screen || admin_pixlites.screen || admin.saving) return;
        if (lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN)) {
            close_admin();
            return;
        }
        lv_dropdown_close(admin.home);
            lv_dropdown_close(admin.accent);
        lv_obj_add_flag(admin.display, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(admin.save, LV_OBJ_FLAG_HIDDEN);
        apply_interface_accent(panel_profile_accent(admin_snapshot));
        sync_backlight();
        show_admin_menu();
        return;
    }
    if (admin.verifying || admin.generation != 0) return;
    admin.activity = lv_tick_get();
    if (strcmp(key, "Sign in") == 0) {
        if (admin.length < 6) {
            lv_label_set_text_static(admin.message, "Enter six to eight digits");
            return;
        }
        memcpy(admin.attempt.code, admin.entered, admin.length);
        admin.attempt.length = admin.length;
        mbedtls_platform_zeroize(admin.entered, sizeof(admin.entered));
        admin.length = 0;
        lv_label_set_text_static(admin.pin, "");
        lv_label_set_text_static(admin.message, "Checking passcode");
        atomic_store(&admin.attempt.done, false);
        admin.verifying = admin.waiting = true;
        if (xTaskCreate(admin_verify, "panel-admin", 4096, NULL, 2, NULL) != pdPASS) {
            mbedtls_platform_zeroize(admin.attempt.code, sizeof(admin.attempt.code));
            admin.verifying = admin.waiting = false;
            lv_label_set_text_static(admin.message, "Administrator access unavailable");
        }
        return;
    }
    if (strcmp(key, "Delete") == 0) {
        if (admin.length != 0) admin.entered[--admin.length] = '\0';
    } else if (admin.length < sizeof(admin.entered) - 1) {
        admin.entered[admin.length++] = key[0];
    }
    char mask[sizeof(admin.entered)] = {0};
    memset(mask, '*', admin.length);
    lv_label_set_text(admin.pin, mask);
}

static void create_admin_keys(void)
{
    if (lv_obj_get_child_cnt(admin.keys)) return;
    static const char *const keys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Delete", "0", "Sign in"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        lv_obj_t *button = panel_button(admin.keys, 98, 52);
        lv_obj_set_pos(button, (i % 3) * 108, (i / 3) * 62);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text_static(label, i==9?LV_SYMBOL_BACKSPACE:keys[i]);
        if(i==11)panel_primary(button);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, admin_key, LV_EVENT_CLICKED, (void *)keys[i]);
    }
}

static void open_admin(lv_event_t *event)
{
    if (admin.verifying || admin.saving || network.running ||
        !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) ||
        (cue_ui->profile.controller_count && !operator_can_act())) return;
    admin.discover_after_sign_in = event && lv_event_get_target(event) == setup.discover &&
        !cue_ui->profile.controller_count;
    lv_label_set_text_static(admin.title,"Admin settings");
    lv_obj_clear_flag(admin.pin,LV_OBJ_FLAG_HIDDEN);
    create_admin_keys();
    clear_web_code();
    admin.activity = lv_tick_get();
    lv_label_set_text_static(admin.message, "Enter the device Admin code");
    lv_obj_align(admin.pin, LV_ALIGN_TOP_MID, 0, 79);
    lv_obj_align(admin.message, LV_ALIGN_TOP_MID, 0, 104);
    lv_obj_clear_flag(admin.keys, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.display, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(admin.save, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(admin.back, 116, 44);
    lv_obj_align(admin.back, LV_ALIGN_BOTTOM_MID, 0, -16);
    hide_navigation();
    lv_obj_clear_flag(admin.surface, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(admin.surface);
}

static void draw_admin(lv_obj_t *screen)
{
    admin.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(admin.surface);
    lv_obj_set_size(admin.surface, 480, 480);
    lv_obj_set_style_bg_color(admin.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(admin.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(admin.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *title = admin.title = lv_label_create(admin.surface);
    lv_label_set_text_static(title, "Admin settings");
    lv_obj_set_width(title,196);lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    admin.pin = lv_label_create(admin.surface);
    lv_obj_set_width(admin.pin,448);lv_obj_set_style_text_align(admin.pin,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_align(admin.pin, LV_ALIGN_TOP_MID, 0, 79);
    admin.message = lv_label_create(admin.surface);
    lv_obj_set_width(admin.message,448);
    lv_obj_set_style_text_align(admin.message, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(admin.message, LV_ALIGN_TOP_MID, 0, 104);
    admin.keys = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(admin.keys);
    lv_obj_clear_flag(admin.keys, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(admin.keys, 314, 242);
    lv_obj_align(admin.keys, LV_ALIGN_TOP_MID, 0, 158);
    create_admin_keys();
    admin.display = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(admin.display);
    lv_obj_clear_flag(admin.display, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(admin.display, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(admin.display, 448, 264);
    lv_obj_align(admin.display, LV_ALIGN_TOP_MID, 0, 100);
    admin.level = lv_label_create(admin.display);
    lv_obj_set_style_text_font(admin.level, panel_font(20), 0);
    lv_obj_align(admin.level, LV_ALIGN_TOP_LEFT, 0, 2);
    admin.slider = lv_slider_create(admin.display);
    lv_obj_set_size(admin.slider, 416, 24);
    lv_obj_set_ext_click_area(admin.slider,12);
    lv_slider_set_range(admin.slider, 25, 100);
    lv_obj_set_style_bg_color(admin.slider, lv_color_hex(interface_accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(admin.slider, lv_color_hex(PANEL_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(admin.slider, lv_color_hex(0xc7c7c7), LV_PART_KNOB);
    lv_obj_set_style_bg_color(admin.slider, lv_color_hex(0xc7c7c7), LV_PART_KNOB | LV_STATE_PRESSED);
    lv_obj_set_style_outline_opa(admin.slider, LV_OPA_TRANSP, LV_PART_KNOB | LV_STATE_FOCUSED);
    lv_obj_align(admin.slider, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_add_event_cb(admin.slider, admin_display_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *home_label = lv_label_create(admin.display);
    lv_label_set_text_static(home_label, "Home page");
    lv_obj_align(home_label, LV_ALIGN_TOP_LEFT, 0, 94);
    admin.home = lv_dropdown_create(admin.display);
    lv_obj_set_size(admin.home, 448, 44);
    lv_obj_align(admin.home, LV_ALIGN_TOP_LEFT, 0, 116);
    lv_obj_add_event_cb(admin.home, admin_display_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *accent_label=lv_label_create(admin.display);
    lv_label_set_text_static(accent_label,"Accent colour");
    lv_obj_align(accent_label,LV_ALIGN_TOP_LEFT,0,180);
    admin.accent=lv_dropdown_create(admin.display);
    lv_obj_set_size(admin.accent,448,44);
    lv_obj_set_style_border_color(admin.accent,lv_color_hex(interface_accent),0);
    lv_obj_align(admin.accent,LV_ALIGN_TOP_LEFT,0,202);
    lv_obj_add_event_cb(admin.accent,admin_display_changed,LV_EVENT_VALUE_CHANGED,NULL);
    admin.save = panel_button(admin.surface, 108, 56);
    lv_obj_t *save_label = lv_label_create(admin.save);
    lv_label_set_text_static(save_label, "Save");
    lv_obj_center(save_label);
    panel_footer_action(admin.save, true);
    panel_primary(admin.save);
    lv_obj_add_flag(admin.save, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(admin.save, admin_display_changed, LV_EVENT_CLICKED, NULL);
    lv_obj_t *back = panel_button(admin.surface, 116, 44);
    admin.back = back;
    lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_t *label = lv_label_create(back);
    lv_label_set_text_static(label, "Back");
    lv_obj_center(label);
    lv_obj_add_event_cb(back, admin_key, LV_EVENT_CLICKED, "Back");
    ESP_ERROR_CHECK(lv_timer_create(admin_poll, 100, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

static void draw_admin_cues(void)
{
    admin.cue_screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(admin.cue_screen);
    lv_obj_set_size(admin.cue_screen, 480, 480);
    lv_obj_set_style_bg_color(admin.cue_screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(admin.cue_screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(admin.cue_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(admin.cue_screen, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *heading = lv_label_create(admin.cue_screen);
    lv_label_set_text_static(heading, "Configure cues");
    lv_obj_set_style_text_font(heading, panel_font(20), 0);
    lv_obj_align(heading, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *cue_back = menu_button(admin.cue_screen, "Back", 112, 44);
    panel_header_action(cue_back);
    lv_obj_add_event_cb(cue_back, close_admin_cues, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_set_width(heading, 184);
    lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
    admin.cue_add = menu_button(admin.cue_screen, "Add cue", 132, 44);
    lv_obj_set_pos(admin.cue_add, 212, 4);
    lv_obj_add_event_cb(admin.cue_add, add_admin_cue, LV_EVENT_SHORT_CLICKED, NULL);
    const char *const names[] = {"Page", "Cue", "Position", "Visibility"};
    lv_obj_t **fields[] = {&admin.cue_page, &admin.cue, &admin.position, &admin.visibility};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        lv_obj_t *label = lv_label_create(admin.cue_screen);
        lv_label_set_text_static(label, names[i]);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 24, 89 + i * 51);
        *fields[i] = lv_dropdown_create(admin.cue_screen);
        lv_obj_set_size(*fields[i], 310, 44);
        lv_obj_align(*fields[i], LV_ALIGN_TOP_RIGHT, -24, 78 + i * 51);
        lv_obj_add_event_cb(*fields[i], admin_cue_changed, LV_EVENT_VALUE_CHANGED, NULL);
    }
    lv_dropdown_set_options_static(admin.visibility, "Visible\nHidden");
    lv_obj_t *label = lv_label_create(admin.cue_screen);
    lv_label_set_text_static(label, "Label");
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, 24, 293);
    admin.rename = menu_button(admin.cue_screen, "", 200, 44);
    lv_obj_align(admin.rename, LV_ALIGN_TOP_RIGHT, -134, 282);
    admin.cue_label = lv_obj_get_child(admin.rename, 0);
    lv_label_set_long_mode(admin.cue_label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(admin.cue_label, 174);
    lv_obj_set_style_text_align(admin.cue_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(admin.rename, open_cue_label, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(admin.rename, admin_cue_changed, LV_EVENT_VALUE_CHANGED, NULL);
    admin.appearance = menu_button(admin.cue_screen, "Style", 100, 44);
    lv_obj_align(admin.appearance, LV_ALIGN_TOP_RIGHT, -24, 282);
    lv_obj_add_event_cb(admin.appearance, open_cue_style, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(admin.appearance, admin_cue_changed, LV_EVENT_VALUE_CHANGED, NULL);
    admin.choose_binding = menu_button(admin.cue_screen, "", 432, 44);
    lv_obj_align(admin.choose_binding, LV_ALIGN_TOP_MID, 0, 334);
    lv_obj_t *file = lv_obj_get_child(admin.choose_binding, 0);
    lv_label_set_long_mode(file, LV_LABEL_LONG_DOT);
    lv_obj_set_width(file, 404);
    lv_obj_set_style_text_align(file, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(admin.choose_binding, open_cue_binding, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(admin.choose_binding, admin_cue_changed, LV_EVENT_VALUE_CHANGED, NULL);
    admin.cue_message = lv_label_create(admin.cue_screen);
    lv_obj_set_width(admin.cue_message, 432);
    lv_obj_set_style_text_align(admin.cue_message, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(admin.cue_message, LV_ALIGN_TOP_MID, 0, 382);
    admin.cue_save = menu_button(admin.cue_screen, "Save cue", 180, 48);
    lv_obj_align(admin.cue_save, LV_ALIGN_BOTTOM_RIGHT, -24, -28);
    panel_primary(admin.cue_save);
    lv_obj_add_event_cb(admin.cue_save, admin_cue_changed, LV_EVENT_SHORT_CLICKED, NULL);
    admin.cue_remove = menu_button(admin.cue_screen, "Remove cue", 180, 48);
    lv_obj_align(admin.cue_remove, LV_ALIGN_BOTTOM_LEFT, 24, -28);
    lv_obj_add_event_cb(admin.cue_remove, open_cue_removal, LV_EVENT_SHORT_CLICKED, NULL);
}

static void wait_for_pointer_release(void)
{
    for (lv_indev_t *input = lv_indev_get_next(NULL); input != NULL; input = lv_indev_get_next(input)) {
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER && input->proc.state == LV_INDEV_STATE_PRESSED) {
            lv_indev_wait_release(input);
        }
    }
}

static void cancel_cue_confirmation(void)
{
    if (!cue_playback.pending) return;
    cue_playback.pending = false;
    cue_playback.confirm_armed = false;
    if (cue_playback.review) {lv_obj_del(cue_playback.review); cue_playback.review=NULL;}
    wait_for_pointer_release();
    lv_obj_add_flag(cue_playback.surface, LV_OBJ_FLAG_HIDDEN);
}

static bool cue_authorized(void *context)
{
    (void)context;
    return cue_playback.demo_state == panel_demo_state() && !panel_demo_enabled() &&
        !atomic_load(&cue_playback.intensity_revoked) && panel_profile_revision() == cue_playback.revision &&
        profile_auth_generation() == cue_playback.generation &&
        esp_timer_get_time() < cue_playback.deadline;
}

static const char *controller_notice(const profile_controller_t *controller)
{
    if (observer.revision != cue_ui->profile.revision || observer.generation != profile_auth_generation()) return NULL;
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i) {
        if (strcmp(controller->mac, cue_ui->profile.controllers[i].mac)) continue;
        switch (panel_observer_connection(&observer.state, i, esp_timer_get_time() / 1000)) {
        case PANEL_CONNECTION_OFFLINE: return "Controller offline";
        case PANEL_CONNECTION_RECONNECTING: return "Reconnecting";
        case PANEL_CONNECTION_ACCESS: return "Credentials needed";
        default: return NULL;
        }
    }
    return NULL;
}

static bool osc_waiting;

// Automation can run behind the local lock. Neither input path can act
// on an old policy, during a network change or without controller authority.
static bool source_allowed(pg_source_t source)
{
    return profile_operator_policy().generation == operator_policy.generation &&
        pg_decide(source, operator_locked || waking, false, false) == PG_RUN;
}

static void prepare_action(pg_source_t source, const char *label, const profile_controller_t *target,
                                    pixlite_action_t action, const profile_cue_playback_t *binding,
                                    const intensity_selection_t *intensity, const pixlite_colour_selection_t *colour)
{
    if (network.leased || osc_waiting || cue_playback.pending || cue_playback.running || !source_allowed(source)) return;
    const unsigned demo = panel_demo_state();
    if (demo & 1u) {
        playback_status("Demo mode. No output commands.");
        return;
    }
    if (!pixlite_playback_enabled()) {
        playback_status("Cue playback is unavailable");
        return;
    }
    if (!board_ethernet_ch390_link_up()) {
        playback_status("Ethernet disconnected");
        return;
    }
    if (target == NULL) {
        playback_status("Cue controller is unavailable");
        return;
    }
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i) {
        if (strcmp(target->mac, cue_ui->profile.controllers[i].mac) == 0 &&
            panel_observer_blocks_control(&observer.state, i)) {
            const char *notice = controller_notice(target);
            playback_status(notice ? notice : "Controller connection pending");
            return;
        }
    }
    atomic_store(&cue_playback.intensity_revoked, false);
    cue_ui->group.count = 0;
    if (cue_playback.review) lv_obj_add_flag(cue_playback.review, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_state(cue_playback.confirm, LV_STATE_DISABLED);
    lv_obj_set_style_text_font(cue_playback.detail,panel_font(20),0);
    cue_playback.controller = *target;
    cue_playback.action = action;
    cue_playback.intensity = intensity ? *intensity : (intensity_selection_t){0};
    cue_playback.colour = colour ? *colour : (pixlite_colour_selection_t){0};
    cue_playback.binding = binding ? *binding : (profile_cue_playback_t){0};
    cue_playback.revision = cue_ui->profile.revision;
    cue_playback.demo_state = demo;
    cue_playback.generation = profile_auth_generation();
    cue_playback.deadline = esp_timer_get_time() + CUE_CONFIRM_US;
    cue_playback.pending = true;
    if (binding) snprintf(cue_playback.confirmation_text, sizeof(cue_playback.confirmation_text), "%s\n%s\n\n%s\n%s", label,
        display_controller(target), binding->file, binding->mode == PROFILE_CUE_FILE_LOOP ? "Loop until stopped" : "Play once");
    else if (colour) {
        snprintf(cue_playback.confirmation_text, sizeof(cue_playback.confirmation_text),
            "%s\n%s\n\n%s | %s\nR %u  G %u  B %u\nW %u  X %u", label, display_controller(target),
            colour->layout.pixel_type, colour->layout.channels == 3 ? "RGB" : colour->layout.channels == 4 ? "RGBW" : "RGBWX",
            panel_colour_value(colour->values[0], 0, colour->rgb_level), panel_colour_value(colour->values[1], 1, colour->rgb_level), panel_colour_value(colour->values[2], 2, colour->rgb_level), colour->values[3], colour->values[4]);
    } else if (intensity) {
        const char *output = intensity_outputs[intensity->output];
        if (action == PIXLITE_ACTION_INTENSITY_SET) {
            snprintf(cue_playback.confirmation_text, sizeof(cue_playback.confirmation_text), "%s\n%s\n\n%s at %u%%", label, display_controller(target),
                output, intensity->percent);
        } else {
            snprintf(cue_playback.confirmation_text, sizeof(cue_playback.confirmation_text), "%s\n%s\n\n%s returns to low programmed priority",
                label, display_controller(target), output);
        }
    } else snprintf(cue_playback.confirmation_text, sizeof(cue_playback.confirmation_text), "%s\n%s\n\n%s", label, display_controller(target),
        action == PIXLITE_ACTION_BLANK ? "Blank output until the controller mode changes." : "Return control to the live input.");
    lv_label_set_text(cue_playback.detail, cue_playback.confirmation_text);
    lv_label_set_text_static(lv_obj_get_child(cue_playback.confirm, 0), binding ? "Play on controller" : label);
    lv_obj_clear_flag(cue_playback.surface, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(cue_playback.surface);
}

static void offer_controller_action(const char *label, const profile_controller_t *target,
                                    pixlite_action_t action, const profile_cue_playback_t *binding,
                                    const intensity_selection_t *intensity, const pixlite_colour_selection_t *colour)
{
    prepare_action(PG_TOUCH, label, target, action, binding, intensity, colour);
}

static bool saved_group_colour(size_t slot, size_t member, pixlite_colour_selection_t *selection)
{
    const profile_cue_colour_t *saved = &cue_ui->profile.colours[slot];
    if (!panel_profile_valid_colour(saved)) return false;
    const unsigned order = cue_ui->profile.white_orders[member];
    const bool assigned = saved->white_mode == PROFILE_COLOUR_WARM_COOL;
    *selection = (pixlite_colour_selection_t){.layout = {.channels = saved->channels}, .colour_16bit = saved->bits == 16, .rgb_level = saved->rgb_level};
    strcpy(selection->layout.pixel_type, saved->pixel_type);
    for (unsigned channel=0; channel<5; ++channel) selection->values[channel] = saved->values[channel];
    if (assigned && order == PROFILE_WHITE_COOL_WARM) {
        selection->values[3] = saved->values[4]; selection->values[4] = saved->values[3];
    }
    return true;
}

static void show_group_confirmation(void)
{
    const unsigned index = cue_ui->group.review;
    const panel_group_member_t *member = &cue_ui->group.members[index];
    char details[160];
    if (member->binding.mode == PROFILE_CUE_COLOUR) {
        const pixlite_colour_selection_t *colour = &cue_ui->group.colours[index];
        snprintf(details,sizeof(details),"%s | %u channels\nR %u G %u B %u W %u X %u",colour->layout.pixel_type,
            colour->layout.channels,panel_colour_value(colour->values[0], 0, colour->rgb_level),panel_colour_value(colour->values[1], 1, colour->rgb_level),panel_colour_value(colour->values[2], 2, colour->rgb_level),colour->values[3],colour->values[4]);
    } else {
        char title[PIXLITE_MEDIA_NAME_BYTES];
        panel_member_title(member, title);
        snprintf(details,sizeof(details),"%s\n%s",title,panel_member_action(member));
    }
    lv_obj_set_style_text_font(cue_playback.detail,panel_font(16),0);
    snprintf(cue_playback.confirmation_text,sizeof(cue_playback.confirmation_text),
        "%s | %u of %u\n%s\n\n%s\nSequential, not synchronised", cue_ui->group.name,index+1,cue_ui->group.count,
        display_controller(&member->controller),details);
    lv_label_set_text(cue_playback.detail,cue_playback.confirmation_text);
    if (index + 1 < cue_ui->group.count) {
        lv_obj_add_state(cue_playback.confirm,LV_STATE_DISABLED);
        lv_obj_clear_flag(cue_playback.review,LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_state(cue_playback.confirm,LV_STATE_DISABLED);
        lv_obj_add_flag(cue_playback.review,LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text_static(lv_obj_get_child(cue_playback.confirm,0),"Confirm group");
}

static void review_group_confirmation(lv_event_t *event)
{
    if (!cue_playback.pending || !cue_authorized(NULL) ||
        lv_indev_get_type(lv_event_get_indev(event)) != LV_INDEV_TYPE_POINTER ||
        cue_ui->group.review + 1 >= cue_ui->group.count) return;
    ++cue_ui->group.review;
    show_group_confirmation();
}

// The tile and dispatch must agree. Losing one controller can only
// disable the tile when there are no other usable members left.
static uint16_t available_group_members(const profile_group_t *group, unsigned slot)
{
    const unsigned generation = profile_auth_generation();
    uint16_t offline = 0;
    if (observer.revision == cue_ui->profile.revision && observer.generation == generation)
        for (size_t i = 0; i < cue_ui->profile.controller_count; ++i)
            if ((group->members & (1u << i)) && panel_observer_blocks_control(&observer.state, i))
                offline |= 1u << i;
    const uint16_t missing = cue_ui->media_generation == generation ? cue_ui->group_missing[slot] : 0;
    return panel_group_available(group->members, offline, missing);
}

static void offer_group_playback(pg_source_t source, const char *label, const profile_cue_playback_t *binding, const profile_group_t *group)
{
    if (cue_playback.pending || cue_playback.running || network.leased || !source_allowed(source)) return;
    if (cue_ui->media_generation == profile_auth_generation() && cue_ui->media_missing[binding->slot]) {
        playback_status("Group file unavailable. Refresh each controller catalogue."); return;
    }
    if (!panel_profile_group_files_complete(&cue_ui->profile,binding->slot)) {
        playback_status("Map every group member in Panel pages."); return;
    }
    unsigned count = 0, first = PROFILE_MAX_CONTROLLERS;
    const uint16_t available = available_group_members(group, binding->slot);
    uint16_t blocked = 0;
    for (size_t member=0; member<cue_ui->profile.controller_count; ++member) {
        if (!(group->members & (1u << member))) continue;
        // Keep the original member order in Last action, including skipped members.
        const bool missing = cue_ui->media_generation == profile_auth_generation() &&
            (cue_ui->group_missing[binding->slot] & (1u << member));
        if (!(available & (1u << member))) blocked |= 1u << count;
        else if (first == PROFILE_MAX_CONTROLLERS) first = count;
        panel_group_member_t *captured = &cue_ui->group.members[count];
        captured->controller = cue_ui->profile.controllers[member];
        captured->binding = *binding;
        strcpy(captured->binding.mac,captured->controller.mac);
        if (binding->mode <= PROFILE_CUE_FILE_LOOP) strcpy(captured->binding.file,cue_ui->profile.group_files[binding->slot][member]);
        captured->result = missing ? PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE : PIXLITE_PLAY_BLOCKED;
        if (binding->mode == PROFILE_CUE_COLOUR && !saved_group_colour(binding->slot,member,&cue_ui->group.colours[count])) {
            playback_status("Group Colour layouts or white roles differ. Edit the cue."); return;
        }
        ++count;
    }
    if (first == PROFILE_MAX_CONTROLLERS) {
        playback_status("No group members available. Check PixLites."); return;
    }
    const pixlite_action_t action = binding->mode <= PROFILE_CUE_FILE_LOOP ? PIXLITE_ACTION_FILE :
        binding->mode == PROFILE_CUE_LIVE ? PIXLITE_ACTION_LIVE : binding->mode == PROFILE_CUE_BLANK ? PIXLITE_ACTION_BLANK : PIXLITE_ACTION_COLOUR;
    prepare_action(source,label,&cue_ui->group.members[first].controller,action,
        action == PIXLITE_ACTION_FILE ? &cue_ui->group.members[first].binding : NULL,NULL,
        action == PIXLITE_ACTION_COLOUR ? &cue_ui->group.colours[first] : NULL);
    if (!cue_playback.pending) return;
    cue_ui->group.count = count; cue_ui->group.review = 0;
    cue_ui->group.blocked = blocked;
    strcpy(cue_ui->group.name,group->name);
    if (!cue_playback.review) {
        cue_playback.review = menu_button(cue_playback.surface,"Review next member",240,44);
        lv_obj_align(cue_playback.review,LV_ALIGN_BOTTOM_MID,0,-112);
        lv_obj_add_event_cb(cue_playback.review,review_group_confirmation,LV_EVENT_SHORT_CLICKED,NULL);
    }
    show_group_confirmation();
}

static void prepare_playback(pg_source_t source, const char *label, const profile_cue_playback_t *binding)
{
    if (!panel_profile_cue_kind(binding->mode)) return;
    const profile_group_t *group = panel_profile_cue_group(&cue_ui->profile,binding->slot);
    if (group) {offer_group_playback(source,label,binding,group); return;}
    if (binding->mode <= PROFILE_CUE_FILE_LOOP && cue_ui->media_generation == profile_auth_generation()) {
        for (size_t i = 0; i < cue_ui->profile.playback_count; ++i) {
            const profile_cue_playback_t *saved = &cue_ui->profile.playback[i];
            if (panel_profile_cue_group(&cue_ui->profile,saved->slot)) continue;
            if (cue_ui->media_missing[saved->slot] && strcmp(saved->mac, binding->mac) == 0 &&
                strcmp(saved->file, binding->file) == 0) {
                playback_status("File unavailable. Refresh the controller catalogue.");
                return;
            }
        }
    }
    const profile_controller_t *target = NULL;
    size_t target_index = SIZE_MAX;
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i) {
        if (strcmp(binding->mac, cue_ui->profile.controllers[i].mac) == 0) {
            target = &cue_ui->profile.controllers[i];
            target_index = i;
            break;
        }
    }
    if (binding->mode == PROFILE_CUE_COLOUR) {
        if (!target || binding->slot >= PROFILE_MAX_PAGES * PROFILE_MAX_CUES) return;
        const profile_cue_colour_t *saved = &cue_ui->profile.colours[binding->slot];
        if (!panel_profile_valid_colour(saved)) {
            playback_status("Saved Colour unavailable. Edit the cue.");
            return;
        }
        const unsigned order = cue_ui->profile.white_orders[target_index];
        const bool assigned = saved->channels == 5 && order != PROFILE_WHITE_UNASSIGNED;
        if (saved->white_mode != (assigned ? PROFILE_COLOUR_WARM_COOL : PROFILE_COLOUR_RAW)) {
            playback_status("White channel mapping changed. Edit the Colour cue.");
            return;
        }
        pixlite_colour_selection_t selection = {.layout = {.channels = saved->channels}, .colour_16bit = saved->bits == 16, .rgb_level = saved->rgb_level};
        snprintf(selection.layout.pixel_type, sizeof(selection.layout.pixel_type), "%s", saved->pixel_type);
        for (size_t i = 0; i < 5; ++i) selection.values[i] = saved->values[i];
        if (assigned && order == PROFILE_WHITE_COOL_WARM) {
            selection.values[3] = saved->values[4];
            selection.values[4] = saved->values[3];
        }
        prepare_action(source, label, target, PIXLITE_ACTION_COLOUR, NULL, NULL, &selection);
        return;
    }
    const pixlite_action_t action = binding->mode <= PROFILE_CUE_FILE_LOOP ? PIXLITE_ACTION_FILE :
        binding->mode == PROFILE_CUE_LIVE ? PIXLITE_ACTION_LIVE : PIXLITE_ACTION_BLANK;
    prepare_action(source, label, target, action, action == PIXLITE_ACTION_FILE ? binding : NULL, NULL, NULL);
}

static void offer_file_playback(const char *label, const profile_cue_playback_t *binding)
{
    prepare_playback(PG_TOUCH, label, binding);
}

static void play_group_rows(const pixlite_play_request_t *request)
{
    // Keep skipped members in their original positions in Last action.
    // The compact work list holds snapshots only until both workers join.
    const unsigned total = cue_ui->group.count;
    if (!total || total > PG_CUE_TARGETS) return;
    pixlite_native_row_t *rows = calloc(total, sizeof(*rows));
    if (!rows) return;
    unsigned indices[PG_CUE_TARGETS], count = 0;
    for (unsigned i = 0; i < total; ++i) {
        if (cue_ui->group.blocked & (1u << i)) continue;
        panel_group_member_t *member = &cue_ui->group.members[i];
        if (!panel_member_request(member, request, &cue_ui->group.colours[i], &rows[count].request)) continue;
        indices[count] = i;
        rows[count++].controller = &member->controller;
    }
    pixlite_play_native_batch(rows, count, cue_playback.revision, cue_playback.generation);
    for (unsigned i = 0; i < count; ++i)
        cue_ui->group.members[indices[i]].result = rows[i].result;
    free(rows);
}

static void play_cue_worker(void *context)
{
    (void)context;
    pixlite_play_request_t request = {.action = cue_playback.action,
        .file = cue_playback.action == PIXLITE_ACTION_FILE ? cue_playback.binding.file : NULL,
        .loop = (cue_playback.binding.mode == PROFILE_CUE_FILE_LOOP), .authorized = cue_authorized,
        .colour = cue_playback.colour,
        .intensity_output = cue_playback.intensity.output, .intensity_percent = cue_playback.intensity.percent};
    if (cue_ui->group.count) {
        bool preflight = true;
        const pixlite_native_authority_t authority = {.revision=cue_playback.revision,.generation=cue_playback.generation,
            .authorized=cue_authorized};
        if (cue_playback.action == PIXLITE_ACTION_COLOUR) for (unsigned member=0; member<cue_ui->group.count; ++member) {
            if (cue_ui->group.blocked & (1u << member)) continue;
            pixlite_colour_layout_t layout = {0};
            const panel_group_member_t *captured = &cue_ui->group.members[member];
            if (!cue_authorized(NULL) || pixlite_read_native_colour_layout(&captured->controller,&authority,&layout) != PIXLITE_VERIFY_OK ||
                !pixlite_colour_layout_matches(&layout,&layout) || layout.channels > cue_ui->group.colours[member].layout.channels) {preflight=false; break;}
            const profile_cue_colour_t *saved = &cue_ui->profile.colours[captured->binding.slot];
            if (saved->white_mode == PROFILE_COLOUR_WARM_COOL && layout.channels != 3) {
                size_t index = 0;
                while (index < cue_ui->profile.controller_count && strcmp(cue_ui->profile.controllers[index].mac,captured->controller.mac)) ++index;
                if (layout.channels != 5 || index == cue_ui->profile.controller_count ||
                    cue_ui->profile.white_orders[index] == PROFILE_WHITE_UNASSIGNED) {preflight=false; break;}
            }
            cue_ui->group.colours[member].layout = layout;
            for (unsigned channel=layout.channels; channel<5; ++channel) cue_ui->group.colours[member].values[channel]=0;
        }
        if (preflight) play_group_rows(&request);
        cue_playback.result = PIXLITE_PLAY_VERIFIED;
        for (unsigned member=0; member<cue_ui->group.count; ++member)
            if (cue_ui->group.members[member].result != PIXLITE_PLAY_VERIFIED) cue_playback.result = PIXLITE_PLAY_BLOCKED;
        atomic_store(&cue_playback.done,true);
        vTaskDelete(NULL);
        return;
    }
    cue_playback.result = cue_authorized(NULL)
        ? pixlite_play_native_controller(&cue_playback.controller, cue_playback.revision, cue_playback.generation, &request)
        : PIXLITE_PLAY_BLOCKED;
    atomic_store(&cue_playback.done, true);
    vTaskDelete(NULL);
}

static bool intensity_pending_action(void)
{
    return cue_playback.action == PIXLITE_ACTION_INTENSITY_SET || cue_playback.action == PIXLITE_ACTION_INTENSITY_RELEASE;
}

static void start_cue_playback(pg_source_t source)
{
    if (!source_allowed(source) || !cue_authorized(NULL)) {
        playback_status(intensity_pending_action() ? "Intensity confirmation expired or changed" :
            cue_playback.action == PIXLITE_ACTION_COLOUR ? "Colour confirmation expired or changed" : "Playback confirmation expired or changed");
        return;
    }
    const int64_t dispatch_deadline = esp_timer_get_time() + PIXLITE_FOREGROUND_TIMEOUT_US;
    if (dispatch_deadline < cue_playback.deadline) cue_playback.deadline = dispatch_deadline;
    atomic_store(&cue_playback.done, false);
    cue_playback.running = true;
    playback_status(intensity_pending_action() ? "Checking controller and output" :
        cue_playback.action == PIXLITE_ACTION_COLOUR ? "Checking controller before applying colour" :
        cue_playback.action == PIXLITE_ACTION_FILE ? "Checking controller and media" :
        cue_playback.action == PIXLITE_ACTION_LIVE ? "Returning to Live" : "Checking controller mode");
    if (xTaskCreate(play_cue_worker, "panel-playback", CUE_PLAYBACK_STACK_BYTES, NULL, 2, NULL) != pdPASS) {
        cue_playback.running = false;
        playback_status(intensity_pending_action() ? "Could not start intensity action" :
            cue_playback.action == PIXLITE_ACTION_COLOUR ? "Could not start colour action" : "Could not start playback");
    } else {
        invalidate_media_mode();
        if (intensity_pending_action()) invalidate_media_intensity();
    }
}

static void run_touch_binding(const char *label, const profile_cue_playback_t *binding)
{
    // Only saved tiles use this policy. Manual Controls retain their own prompts.
    if (cue_playback.pending || cue_playback.running || waking || !operator_can_act()) return;
    const bool confirm = !cue_ui->profile.visuals[binding->slot].immediate_touch;
    offer_file_playback(label, binding);
    if (cue_playback.pending && pg_decide(PG_TOUCH, operator_locked, confirm, false) == PG_RUN) {
        cancel_cue_confirmation();
        start_cue_playback(PG_TOUCH);
    }
}

static void confirm_cue_clicked(lv_event_t *event)
{
    lv_indev_t *pointer = lv_event_get_indev(event);
    if (cue_ui->group.count && cue_ui->group.review + 1 < cue_ui->group.count && lv_event_get_target(event) == cue_playback.confirm) return;
    if (!cue_playback.pending || lv_indev_get_type(pointer) != LV_INDEV_TYPE_POINTER) return;
    const bool play_button = lv_event_get_target(event) == cue_playback.confirm;
    const lv_event_code_t code = lv_event_get_code(event);
    if (play_button && code == LV_EVENT_PRESSED) {
        lv_indev_get_point(pointer, &cue_playback.confirm_origin);
        cue_playback.confirm_armed = true;
        return;
    }
    if (play_button && cue_playback.confirm_armed) {
        lv_point_t point;
        lv_indev_get_point(pointer, &point);
        const int32_t dx = point.x - cue_playback.confirm_origin.x;
        const int32_t dy = point.y - cue_playback.confirm_origin.y;
        if (dx * dx + dy * dy > SWIPE_SLOP_PX * SWIPE_SLOP_PX) cue_playback.confirm_armed = false;
    }
    if (code != LV_EVENT_SHORT_CLICKED || (play_button && !cue_playback.confirm_armed)) return;
    cancel_cue_confirmation();
    if (!play_button) {
        playback_status("Cancelled. No change made.");
        return;
    }
    start_cue_playback(PG_TOUCH);
}

static const char *missing_media_message(const char *file)
{
    const char *extension = strrchr(file, '.');
    return extension && strcmp(extension, ".pl") == 0 ? "Playlist missing" : "Scene missing";
}

static void poll_cue_playback(lv_timer_t *timer)
{
    (void)timer;
    static unsigned shown_demo;
    const unsigned demo = panel_demo_state();
    if (shown_demo != demo) {
        shown_demo = demo;
        cancel_cue_confirmation();
        if (!admin_media_open() && !admin.colour_staging) close_media();
        close_devices();
        close_web_access();
        lv_obj_add_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
        render_cue_page();
        lv_label_set_text_static(cue_ui->status, idle_cue_status());
        sync_navigation();
    }
    pixlite_prune_native_credentials(panel_profile_revision(), profile_auth_generation());
    panel_colour_ui_poll();
    poll_media();
    poll_controllers();
    if (cue_ui->media_generation != profile_auth_generation()) {
        const bool changed = memchr(cue_ui->media_missing, 1, sizeof(cue_ui->media_missing)) != NULL;
        memset(cue_ui->media_missing, 0, sizeof(cue_ui->media_missing));
        memset(cue_ui->group_missing,0,sizeof(cue_ui->group_missing));
        cue_ui->media_generation = profile_auth_generation();
        if (changed) {
            wait_for_pointer_release();
            render_cue_page();
        }
    }
    if (last_action.message) sync_last_action();
    if (cue_playback.pending && !cue_authorized(NULL)) {
        cancel_cue_confirmation();
        if (cue_playback.revision == panel_profile_revision() && cue_playback.generation == profile_auth_generation())
            playback_status("Confirmation expired. No change made.");
    }
    if (!cue_playback.running || !atomic_load(&cue_playback.done)) return;
    cue_playback.running = false;
    static const char *const feedback[] = {
        [PIXLITE_PLAY_BLOCKED] = "Playback blocked before sending",
        [PIXLITE_PLAY_REJECTED] = "Controller refused playback",
        [PIXLITE_PLAY_UNKNOWN] = "Playback outcome unknown. Check controller.",
        [PIXLITE_PLAY_ACCEPTED] = "Accepted. Playback could not be verified.",
        [PIXLITE_PLAY_VERIFIED] = "Controller readback confirmed playback",
        [PIXLITE_PLAY_PASSWORD] = "Enable touchscreen credentials in PixLites",
        [PIXLITE_PLAY_PLAYLIST_SCENE_MISSING] = "Scene missing from playlist",
    };
    static const char *const intensity_feedback[] = {
        [PIXLITE_PLAY_BLOCKED] = "Intensity action blocked before sending",
        [PIXLITE_PLAY_REJECTED] = "Controller refused intensity change",
        [PIXLITE_PLAY_UNKNOWN] = "Intensity outcome unknown. Refresh before another change.",
        [PIXLITE_PLAY_ACCEPTED] = "Accepted. Intensity readback did not match.",
        [PIXLITE_PLAY_VERIFIED] = "Controller readback confirmed intensity",
        [PIXLITE_PLAY_PASSWORD] = "Enable touchscreen credentials in PixLites",
    };
    static const char *const colour_feedback[] = {
        [PIXLITE_PLAY_BLOCKED] = "Colour action blocked before sending",
        [PIXLITE_PLAY_REJECTED] = "Controller refused colour change",
        [PIXLITE_PLAY_UNKNOWN] = "Colour outcome unknown. Check controller.",
        [PIXLITE_PLAY_ACCEPTED] = "Accepted. Colour readback did not match.",
        [PIXLITE_PLAY_VERIFIED] = "Controller readback confirmed colour",
        [PIXLITE_PLAY_PASSWORD] = "Enable touchscreen credentials in PixLites",
    };
    const char *message = (intensity_pending_action() ? intensity_feedback :
        cue_playback.action == PIXLITE_ACTION_COLOUR ? colour_feedback : feedback)[cue_playback.result];
    if (cue_playback.result == PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE || cue_playback.result == PIXLITE_PLAY_MEDIA_MISSING)
        message = missing_media_message(cue_playback.binding.file);
    if (cue_playback.result == PIXLITE_PLAY_VERIFIED) {
        if (cue_playback.action == PIXLITE_ACTION_LIVE) message = "Controller readback confirmed Live";
        else if (cue_playback.action == PIXLITE_ACTION_BLANK) message = "Controller readback confirmed Blank";
        else if (cue_playback.action == PIXLITE_ACTION_INTENSITY_RELEASE) message = "Controller readback confirmed release";
    }
    if (cue_ui->group.count) message = cue_playback.result == PIXLITE_PLAY_VERIFIED ?
        "Group readbacks confirmed. See member results." : "Group has unconfirmed members. See results.";
    if (cue_playback.demo_state != panel_demo_state()) return;
    if (cue_playback.revision == panel_profile_revision() && cue_playback.generation == profile_auth_generation()) {
        // Drop pre-command samples and bring affected targets forward in
        // the normal read queue. Intensity changes do not replace playback.
        if (!intensity_pending_action()) {
            for (size_t i = 0; i < observer.state.count; ++i) {
                const char *mac = cue_ui->profile.controllers[i].mac;
                bool affected = !strcmp(mac, cue_playback.controller.mac);
                for (size_t j = 0; j < cue_ui->group.count; ++j)
                    affected |= !strcmp(mac, cue_ui->group.members[j].controller.mac);
                if (affected) {
                    observer.playback[i].status.mode = NULL;
                    observer.state.entries[i].next_read = 0;
                }
            }
        }
        portENTER_CRITICAL(&last_action_lock);
        last_action.group_count = cue_ui->group.count;
        strcpy(last_action.group_name,cue_ui->group.name);
        if (cue_ui->group.count) memcpy(last_action.members,cue_ui->group.members,
            cue_ui->group.count * sizeof(last_action.members[0]));
        more.result_page = 0;
        last_action.message = message;
        last_action.controller = cue_playback.controller;
        last_action.binding = cue_playback.binding;
        last_action.action = cue_playback.action;
        last_action.colour = cue_playback.colour;
        last_action.revision = cue_playback.revision;
        last_action.generation = cue_playback.generation;
        portEXIT_CRITICAL(&last_action_lock);
        sync_last_action();
        if (!lv_obj_has_flag(more.result_surface, LV_OBJ_FLAG_HIDDEN)) show_last_action(NULL);
    }
    const char *picker_target = panel_colour_ui_selected_mac();
    if (picker_target && !cue_ui->group.count && !strcmp(picker_target, cue_playback.controller.mac)) {
        panel_colour_ui_invalidate();
        if (cue_playback.result == PIXLITE_PLAY_VERIFIED) {
            if (cue_playback.action == PIXLITE_ACTION_COLOUR) message = "Colour applied. Refresh before another change.";
            else if (cue_playback.action == PIXLITE_ACTION_LIVE) message = "Live input restored. Refresh before another change.";
        }
    }
    playback_status(message);
    animate_surface(cue_ui->status, surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_FEEDBACK_MS, NULL);
}

static void draw_cue_confirmation(lv_obj_t *screen)
{
    cue_playback.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(cue_playback.surface);
    lv_obj_set_size(cue_playback.surface, 480, 480);
    lv_obj_set_style_bg_color(cue_playback.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(cue_playback.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(cue_playback.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(cue_playback.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *title = lv_label_create(cue_playback.surface);
    lv_label_set_text_static(title, "Confirm playback");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 44);
    cue_playback.detail = lv_label_create(cue_playback.surface);
    lv_obj_set_width(cue_playback.detail, 408);
    lv_obj_set_style_text_font(cue_playback.detail, panel_font(20), 0);
    lv_obj_set_style_text_align(cue_playback.detail, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(cue_playback.detail, LV_ALIGN_TOP_MID, 0, 112);

    lv_obj_t *cancel = panel_button(cue_playback.surface, 168, 52);
    panel_footer_action(cancel, false);
    lv_obj_t *label = lv_label_create(cancel);
    lv_label_set_text_static(label, "Cancel");
    lv_obj_center(label);
    lv_obj_add_event_cb(cancel, confirm_cue_clicked, LV_EVENT_SHORT_CLICKED, NULL);

    cue_playback.confirm = panel_button(cue_playback.surface, 168, 52);
    panel_footer_action(cue_playback.confirm, true);
    panel_primary(cue_playback.confirm);
    label = lv_label_create(cue_playback.confirm);
    lv_label_set_text_static(label, "Play on controller");
    lv_obj_center(label);
    lv_obj_add_event_cb(cue_playback.confirm, confirm_cue_clicked, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(cue_playback.confirm, confirm_cue_clicked, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(cue_playback.confirm, confirm_cue_clicked, LV_EVENT_SHORT_CLICKED, NULL);
    ESP_ERROR_CHECK(lv_timer_create(poll_cue_playback, 100, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

enum {
    WAKE_ENTRY_MS = 200, WAKE_EXIT_MS = 160,
    WAKE_DIM_AFTER_MS = 60000, WAKE_DARK_AFTER_MS = 300000, WAKE_DIM_PERCENT = 10,
    WAKE_BACKLIGHT_FADE_MS = 200
};

static void apply_backlight(void *object, int32_t brightness)
{
    (void)object;
    if (brightness == applied_backlight) return;
    const esp_err_t result = board_backlight_set(brightness);
    if (result == ESP_OK) applied_backlight = brightness;
    else {
        applied_backlight = -1;
        ESP_ERROR_CHECK_WITHOUT_ABORT(result);
    }
}

static void sync_backlight(void)
{
    if (!first_frame_drawn) return;
    const bool active = admin_session_active();
    const bool current = active && admin.revision == panel_profile_revision();
    int brightness = current ? admin_snapshot->brightness : cue_ui->profile.brightness;
    const bool display_preview = active && !lv_obj_has_flag(admin.display, LV_OBJ_FLAG_HIDDEN) &&
        !admin.cue_screen && !network.screen && !network.leased &&
        (current || (admin.saving && admin.change.kind == ADMIN_SAVE_DISPLAY));
    if (display_preview) brightness = lv_slider_get_value(admin.slider);
    const bool sleeping = !identify_surface && !waking && !lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN);
    if (identify_surface && brightness < 20) brightness = 20;
    if (sleeping) {
        const uint32_t elapsed = lv_tick_elaps(wake_started_at);
        if (elapsed >= WAKE_DARK_AFTER_MS) brightness = 0;
        else if (elapsed >= WAKE_DIM_AFTER_MS && brightness > WAKE_DIM_PERCENT) brightness = WAKE_DIM_PERCENT;
    }
    if (lv_anim_get(wake_screen, apply_backlight)) {
        if (sleeping && target_backlight == brightness) return;
        lv_anim_del(wake_screen, apply_backlight);
    }
    target_backlight = brightness;
    if (sleeping && brightness > 0 && applied_backlight > brightness) {
        animate_surface(wake_screen, apply_backlight, applied_backlight, brightness, WAKE_BACKLIGHT_FADE_MS, NULL);
    } else apply_backlight(wake_screen, brightness);
}

static void show_setup(bool visible)
{
    close_web_access();
    lv_obj_add_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
    if (visible) {
        lv_obj_clear_flag(ethernet_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(more.address, LV_OBJ_FLAG_HIDDEN);
        close_admin();
        cancel_cue_confirmation();
        lv_obj_add_flag(operator_surface, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(setup.surface, LV_OBJ_FLAG_HIDDEN);
        lv_anim_del(wake_screen, surface_opacity);
        lv_obj_add_flag(wake_screen, LV_OBJ_FLAG_HIDDEN);
        waking = false;
    } else {
        lv_obj_add_flag(ethernet_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(more.address, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(setup.surface, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(operator_surface, LV_OBJ_FLAG_HIDDEN);
    }
    lv_disp_trig_activity(lv_obj_get_disp(setup.surface));
}

static void apply_interface_accent(uint32_t accent);

static void update_profile(lv_timer_t *timer)
{
    (void)timer;
    refresh_cue_logo();
    if ((code_timer != NULL || (!lv_obj_has_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN) &&
            !lv_obj_has_flag(more.reveal, LV_OBJ_FLAG_HIDDEN))) && profile_initial_code() == NULL) {
        clear_web_code();
    }
    panel_profile_snapshot(refresh_snapshot);
    if (refresh_snapshot->revision == cue_ui->profile.revision) {
        return;
    }
    const bool setup_changed = (refresh_snapshot->controller_count == 0) != (cue_ui->profile.controller_count == 0);
    /* A held pointer belongs to the old view. Never retarget its release to a rebuilt cue. */
    wait_for_pointer_release();
    cancel_cue_confirmation();
    close_media();
    close_devices();
    panel_language_apply(refresh_snapshot->language);
    uint32_t accent = panel_profile_accent(refresh_snapshot);
    if (admin.generation && admin.revision == refresh_snapshot->revision &&
        !lv_obj_has_flag(admin.display,LV_OBJ_FLAG_HIDDEN)) {
        const unsigned selected = lv_dropdown_get_selected(admin.accent);
        const uint32_t draft = selected < 5 ? accent_presets[selected] : admin.saved_accent;
        accent = draft ? draft-1 : PANEL_ORANGE;
    }
    apply_interface_accent(accent);
    const char *current = cue_ui->profile.pages[cue_ui->index].id;
    size_t index = refresh_snapshot->home_page;
    if (strcmp(refresh_snapshot->pages[refresh_snapshot->home_page].id, cue_ui->profile.pages[cue_ui->profile.home_page].id) == 0) {
        for (size_t i = 0; i < refresh_snapshot->page_count; ++i) {
            if (strcmp(refresh_snapshot->pages[i].id, current) == 0) {
                index = i;
                break;
            }
        }
    }
    if (refresh_snapshot->idle_minutes != cue_ui->profile.idle_minutes || refresh_snapshot->wake_enabled != cue_ui->profile.wake_enabled) {
        lv_disp_trig_activity(lv_obj_get_disp(wake_screen));
        if ((!refresh_snapshot->wake_enabled || refresh_snapshot->idle_minutes == 0) && !waking) {
            lv_anim_del(wake_screen, surface_opacity);
            lv_obj_add_flag(wake_screen, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (wake_title) lv_label_set_text(wake_title, refresh_snapshot->wake_title);
    cue_ui->profile = *refresh_snapshot;
    memset(cue_ui->media_missing, 0, sizeof(cue_ui->media_missing));
    memset(cue_ui->group_missing,0,sizeof(cue_ui->group_missing));
    cue_ui->media_generation = profile_auth_generation();
    sync_last_action();
    sync_devices_button();
    cue_ui->index = index;
    render_cue_page();
    if (setup_changed) {
        show_setup(refresh_snapshot->controller_count == 0);
        sync_operator_lock();
    }
    sync_backlight();
    lv_anim_del(cue_ui->status, surface_opacity);
    surface_opacity(cue_ui->status, LV_OPA_COVER);
    if (!cue_playback.running) lv_label_set_text_static(cue_ui->status, idle_cue_status());
    ESP_LOGI(TAG, "Profile revision %lu applied, brightness %lu%%",
             (unsigned long)refresh_snapshot->revision, (unsigned long)refresh_snapshot->brightness);
}

static void wake_finished(lv_anim_t *animation)
{
    lv_obj_add_flag(animation->var, LV_OBJ_FLAG_HIDDEN);
    lv_disp_trig_activity(lv_obj_get_disp(animation->var));
    waking = false;
}

static void wake_pressed(lv_event_t *event)
{
    lv_indev_t *pointer = lv_event_get_indev(event);
    if (lv_indev_get_type(pointer) == LV_INDEV_TYPE_POINTER) lv_indev_wait_release(pointer);
    if (waking) return;
    waking = true;
    sync_backlight();
    animate_surface(wake_screen, surface_opacity, lv_obj_get_style_opa(wake_screen, 0),
                    LV_OPA_TRANSP, WAKE_EXIT_MS, wake_finished);
}

static void enter_wake_screen(void)
{
    close_admin();
    close_web_access();
    clear_operator_entry();
    cancel_cue_confirmation();
    close_media();
    close_devices();
    hide_last_action();
    wake_started_at = lv_tick_get();
    hide_navigation();
#ifdef ESP_PLATFORM
    const screensaver_state_t artwork = panel_screensaver_state();
    static uint8_t *custom;
    static uint32_t cached_revision;
    wake_image.data = artwork.mode == SCREENSAVER_LABS ? labs_screensaver_pixels : NULL;
    if (artwork.mode == SCREENSAVER_CUSTOM) {
        if (!custom) custom = panel_screensaver_buffer();
        if (custom && (cached_revision == artwork.revision ||
            panel_screensaver_read(artwork.revision, custom) == ESP_OK)) {
            wake_image.data = custom;
            cached_revision = artwork.revision;
        } else cached_revision = 0;
    }
    lv_img_cache_invalidate_src(&wake_image);
    if (wake_image.data) {
        lv_img_set_src(wake_art, &wake_image);
        lv_obj_clear_flag(wake_art, LV_OBJ_FLAG_HIDDEN);
    } else lv_obj_add_flag(wake_art, LV_OBJ_FLAG_HIDDEN);
#endif
    lv_obj_clear_flag(wake_screen, LV_OBJ_FLAG_HIDDEN);
    animate_surface(wake_screen, surface_opacity, LV_OPA_TRANSP, LV_OPA_COVER, WAKE_ENTRY_MS, NULL);
}

static void check_idle(lv_timer_t *timer)
{
    (void)timer;
    sync_operator_lock();
    sync_backlight();
    if (cue_ui->profile.controller_count == 0 || !cue_ui->profile.wake_enabled || !cue_ui->profile.idle_minutes ||
        !lv_obj_has_flag(wake_screen, LV_OBJ_FLAG_HIDDEN) ||
        lv_disp_get_inactive_time(lv_obj_get_disp(wake_screen)) < cue_ui->profile.idle_minutes * 60000U) return;
    enter_wake_screen();
}

static const char *web_code_prompt(void)
{
    return "Web access code";
}

static void clear_web_code(void)
{
    if (code_timer != NULL) {
        lv_timer_del(code_timer);
        code_timer = NULL;
    }
    lv_label_set_text_static(code_label, web_code_prompt());
    if (profile_initial_code() == NULL) {
        lv_label_set_text_static(more.code, "Use your configured web access code.");
        lv_obj_add_flag(more.reveal, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text_static(more.code, "");
        lv_obj_clear_flag(more.reveal, LV_OBJ_FLAG_HIDDEN);
    }
}

static void close_web_access(void)
{
    clear_web_code();
    lv_obj_add_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN);
    sync_navigation();
}

static void hide_code(lv_timer_t *timer)
{
    (void)timer;
    code_timer = NULL;
    clear_web_code();
}

static void show_code(lv_event_t *event)
{
    if (cue_ui->profile.controller_count && !operator_can_act()) return;
    lv_obj_t *label = lv_event_get_user_data(event);
    if (label == more.code && lv_obj_has_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN)) return;
    const char *initial = profile_initial_code();
    if (initial == NULL) {
        lv_label_set_text_static(label, "Web code changed");
        return;
    }
    if (code_timer != NULL) {
        return;
    }
    code_timer = lv_timer_create(hide_code, WEB_CODE_REVEAL_MS, label);
    if (code_timer != NULL) {
        lv_timer_set_repeat_count(code_timer, 1);
        lv_label_set_text_fmt(label, label == code_label ? "%s" : "Code: %s", initial);
        if (label == more.code) lv_obj_add_flag(more.reveal, LV_OBJ_FLAG_HIDDEN);
    }
}

static void open_web_access(lv_event_t *event)
{
    (void)event;
    if (!operator_can_act()) return;
    clear_web_code();
    hide_navigation();
    lv_obj_clear_flag(more.access_surface, LV_OBJ_FLAG_HIDDEN);
    enter_page(more.access_surface);
}

static void back_from_web_access(lv_event_t *event)
{
    (void)event;
    close_web_access();
}

static void toggle_more(lv_event_t *event)
{
    (void)event;
    if (!lv_obj_has_flag(more.surface, LV_OBJ_FLAG_HIDDEN)) {
        close_web_access();
        lv_obj_add_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    sync_last_action();
    lv_obj_clear_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
    enter_page(more.surface);
}

static void sleep_clicked(lv_event_t *event)
{
    (void)event;
    enter_wake_screen();
}

static lv_obj_t *menu_button(lv_obj_t *parent, const char *title, lv_coord_t width, lv_coord_t height)
{
    lv_obj_t *button = panel_button(parent, width, height);
    lv_obj_t *caption = lv_label_create(button);
    lv_label_set_text_static(caption, title);
    lv_obj_center(caption);
    return button;
}

enum { MEDIA_PAGE_SIZE = 3, MEDIA_REPEAT_ONCE = 1, MEDIA_REPEAT_LOOP = 2, POWER_SAMPLE_MS = 15000 };
typedef enum { MEDIA_READ_CATALOGUE, MEDIA_READ_MODE, MEDIA_READ_DIAGNOSTICS, MEDIA_READ_INTENSITY, MEDIA_READ_POWER } media_read_t;
static struct {
    lv_obj_t *surface, *target, *scenes, *playlists, *list, *previous, *next, *repeat, *play, *status;
    lv_obj_t *title, *output, *repeat_sheet;
    lv_obj_t *output_sheet, *mode, *live, *blank, *output_status;
    lv_obj_t *diagnostics, *diagnostic_text;
    bool diagnostic_valid;
    int64_t diagnostic_sampled_at;
    lv_obj_t *power_button;
    bool power_capable;
    struct {
        lv_obj_t *sheet, *readings, *message, *previous, *next;
        pixlite_power_t snapshot;
        unsigned page;
        int64_t sampled_at;
        bool valid;
    } power;
    struct {
        lv_obj_t *sheet, *output, *slider, *requested, *readback, *apply, *release, *message;
        pixlite_intensity_t snapshot;
        int64_t sampled_at;
        unsigned outputs[PIXLITE_INTENSITY_OUTPUTS];
        unsigned count;
        bool valid;
    } intensity;
    const char *last_mode, *output_notice;
    bool last_blank;
    bool loading, ready, cached, showing_playlists, choosing_binding;
    bool operator_playlists, loop, operator_loop;
    bool once[PIXLITE_MAX_MEDIA], row_armed;
    lv_obj_t *row_pressed;
    lv_point_t row_origin;
    size_t repeat_index;
    char repeat_file[PIXLITE_MEDIA_NAME_BYTES];
    char repeat_mac[13];
    size_t page, selected, catalogue_target;
    atomic_uint epoch;
    profile_controller_t controller;
    unsigned load_epoch;
    uint32_t revision;
    unsigned generation;
    int64_t deadline;
    atomic_bool done;
    pixlite_verify_result_t result;
    media_read_t read;
    pixlite_statistics_t statistics;
    pixlite_status_t output_snapshot;
    pixlite_native_catalogue_t catalogue;
    pixlite_native_catalogue_t *pending_catalogue;
} media;

static bool reset_clients_idle(void)
{
    return !media.loading && !media.choosing_binding && !panel_colour_ui_reading();
}

static bool media_is_open(void)
{
    return !lv_obj_has_flag(media.surface, LV_OBJ_FLAG_HIDDEN);
}

static void render_media_list(bool preserve_selection);
static void media_row_action(lv_event_t *event);

static bool media_user_allowed(void)
{
    if (!operator_can_act()) return false;
    if (!media.choosing_binding) return true;
    return admin.cue_screen != NULL && admin.generation != 0 &&
        admin.generation == profile_auth_generation() &&
        lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS && admin.revision == panel_profile_revision();
}

static void playback_status(const char *message)
{
    lv_label_set_text_static(cue_ui->status, message);
    panel_colour_ui_feedback(message);
    if (media_is_open()) lv_label_set_text_static(media.status, message);
    if (media.output_sheet) lv_label_set_text_static(media.output_status, message);
    if (media.intensity.sheet) lv_label_set_text_static(media.intensity.message, message);
}

static void set_button_enabled(lv_obj_t *button, bool enabled)
{
    if (enabled) lv_obj_clear_state(button, LV_STATE_DISABLED);
    else lv_obj_add_state(button, LV_STATE_DISABLED);
    if (button == media.play) {
        lv_obj_t *icon = lv_obj_get_child(button, 1);
        if (icon) lv_obj_set_style_img_recolor(icon, lv_color_hex(enabled ? panel_accent_ink(interface_accent) : PANEL_MUTED), 0);
    }
}

static bool can_blank_media(void)
{
    return media.last_mode && (strcmp(media.last_mode, "live") == 0 ||
        (strcmp(media.last_mode, "playback") == 0 && !media.last_blank));
}

static const char *media_connection_notice(void)
{
    return board_ethernet_ch390_link_up() ? controller_notice(&media.controller) : "Ethernet disconnected";
}

static void update_output_controls(void)
{
    if (!media.output_sheet) return;
    const char *mode = media.last_mode;
    const bool playback = mode && strcmp(mode, "playback") == 0;
    const char *notice = media.output_notice = media_connection_notice();
    if (notice) {
        lv_label_set_text_static(media.mode, notice);
    } else if (!mode) {
        lv_label_set_text_static(media.mode, media.loading ? "Reading controller mode" : "Mode unavailable. Refresh to read.");
    } else {
        const char *label = playback ? "Playback" : strcmp(mode, "live") == 0 ? "Live" :
            strcmp(mode, "record") == 0 ? "Record" : "Test data";
        lv_label_set_text_fmt(media.mode, "Last read: %s", media.last_blank ? "Playback (Blank)" : label);
    }
    set_button_enabled(media.live, !notice && playback);
    set_button_enabled(media.blank, !notice && can_blank_media());
    if (media.power_capable && cue_ui->profile.power_page_enabled) lv_obj_clear_flag(media.power_button, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(media.power_button, LV_OBJ_FLAG_HIDDEN);
}

static void invalidate_media_mode(void)
{
    media.last_mode = NULL;
    media.last_blank = false;
    update_output_controls();
}

static void show_media_mode(const pixlite_status_t *status)
{
    media.last_mode = status->mode;
    media.last_blank = media.last_mode && strcmp(media.last_mode, "playback") == 0 &&
        status->operation && strcmp(status->operation, "Blank") == 0;
    update_output_controls();
}

static bool media_matches_profile(void)
{
    return panel_profile_revision() == media.revision && profile_auth_generation() == media.generation;
}

static bool media_authorized(void *context)
{
    (void)context;
    return atomic_load(&media.epoch) == media.load_epoch && media_matches_profile() &&
        esp_timer_get_time() < media.deadline;
}

static void set_media_repeat(bool loop)
{
    media.loop = loop;
    lv_label_set_text_static(lv_obj_get_child(media.repeat, 0), loop ? "Repeat: Loop" : "Repeat: Play once");
}

static void close_media_repeat(void)
{
    if (media.repeat_sheet) {
        lv_obj_del(media.repeat_sheet);
        media.repeat_sheet = NULL;
    }
    sync_navigation();
}

static void close_media_diagnostics(lv_event_t *event)
{
    (void)event;
    if (!media.diagnostics) return;
    if (media.loading && media.read == MEDIA_READ_DIAGNOSTICS) atomic_fetch_add(&media.epoch, 1);
    lv_obj_del(media.diagnostics);
    media.diagnostics = NULL;
    media.diagnostic_valid = false;
    sync_navigation();
}

static void invalidate_media_intensity(void)
{
    media.intensity.valid = false;
    if (!media.intensity.sheet) return;
    lv_dropdown_close(media.intensity.output);
    set_button_enabled(media.intensity.output, false);
    set_button_enabled(media.intensity.slider, false);
    set_button_enabled(media.intensity.apply, false);
    set_button_enabled(media.intensity.release, false);
    lv_label_set_text_static(media.intensity.readback, "Intensity readback unavailable");
    lv_label_set_text_static(media.intensity.requested, "");
}

static void close_media_intensity(lv_event_t *event)
{
    (void)event;
    if (!media.intensity.sheet) return;
    if (media.loading && media.read == MEDIA_READ_INTENSITY) atomic_fetch_add(&media.epoch, 1);
    if (intensity_pending_action()) {
        if (cue_playback.running) atomic_store(&cue_playback.intensity_revoked, true);
        cancel_cue_confirmation();
    }
    invalidate_media_intensity();
    lv_obj_del(media.intensity.sheet);
    media.intensity.sheet = NULL;
    sync_navigation();
}

static bool media_power_fresh(void)
{
    const int64_t now = esp_timer_get_time();
    return now >= media.power.sampled_at && now - media.power.sampled_at < (int64_t)POWER_SAMPLE_MS * 1000;
}

static void clear_media_power(void)
{
    media.power.valid = false;
    lv_obj_clean(media.power.readings);
    set_button_enabled(media.power.previous, false);
    set_button_enabled(media.power.next, false);
    lv_obj_add_flag(media.power.previous, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(media.power.next, LV_OBJ_FLAG_HIDDEN);
}

static void close_media_power(lv_event_t *event)
{
    (void)event;
    if (!media.power.sheet) return;
    if (media.loading && media.read == MEDIA_READ_POWER) atomic_fetch_add(&media.epoch, 1);
    lv_obj_del(media.power.sheet);
    media.power.sheet = NULL;
    media.power.valid = false;
    sync_navigation();
}

static void close_media_output(lv_event_t *event)
{
    (void)event;
    if (media.output_sheet) {
        close_media_diagnostics(NULL);
        close_media_intensity(NULL);
        close_media_power(NULL);
        lv_obj_del(media.output_sheet);
        media.output_sheet = NULL;
        if (media.cached) render_media_list(true);
    }
    sync_navigation();
}

static void close_media(void)
{
    panel_colour_ui_close();
    if (!media_is_open()) return;
    wait_for_pointer_release();
    atomic_fetch_add(&media.epoch, 1);
    media.ready = false;
    media.cached = false;
    media.power_capable = false;
    invalidate_media_mode();
    lv_dropdown_close(media.target);
    close_media_repeat();
    close_media_output(NULL);
    lv_anim_del(media.surface, page_heading_opacity);
    lv_anim_del(media.surface, surface_opacity);
    lv_anim_del(media.list, surface_opacity);
    lv_obj_clean(media.list);
    lv_obj_add_flag(media.surface, LV_OBJ_FLAG_HIDDEN);
    if (media.choosing_binding) {
        media.showing_playlists = media.operator_playlists;
        set_media_repeat(media.operator_loop);
        media.choosing_binding = false;
    }
    restore_devices();
}

static bool admin_media_open(void)
{
    return media.choosing_binding;
}

static void cancel_admin_media(void)
{
    if (media.choosing_binding) close_media();
}

static void media_worker(void *context)
{
    (void)context;
    const pixlite_native_authority_t authority = {.revision = media.revision, .generation = media.generation,
        .authorized = media_authorized};
    if (media.read == MEDIA_READ_POWER) {
        media.result = pixlite_read_native_power(&media.controller, &authority, &media.power.snapshot);
        media.power.sampled_at = esp_timer_get_time();
    } else if (media.read == MEDIA_READ_DIAGNOSTICS) {
        media.diagnostic_sampled_at = esp_timer_get_time();
        media.result = pixlite_read_native_statistics(&media.controller, &authority, &media.statistics);
    } else if (media.read == MEDIA_READ_INTENSITY) {
        media.intensity.sampled_at = esp_timer_get_time();
        media.result = pixlite_read_native_intensity(&media.controller, &authority, &media.intensity.snapshot);
    } else if (media.read == MEDIA_READ_MODE) {
        media.result = pixlite_read_native_status(&media.controller, &authority, &media.output_snapshot);
    } else {
        media.pending_catalogue = calloc(1, sizeof(*media.pending_catalogue));
        media.result = media.pending_catalogue
            ? pixlite_read_native_catalogue(&media.controller, &authority, media.pending_catalogue)
            : PIXLITE_VERIFY_UNAVAILABLE;
    }
    atomic_store(&media.done, true);
    vTaskDelete(NULL);
}

static void select_media(lv_event_t *event)
{
    if (!media.ready || !board_ethernet_ch390_link_up() || !media_matches_profile() || !media_user_allowed()) return;
    if (media.choosing_binding) admin.activity = lv_tick_get();
    lv_obj_t *button = lv_event_get_target(event);
    size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (lv_obj_get_parent(button) != media.list) { button = lv_obj_get_parent(button); index /= 2; }
    if (index >= media.catalogue.count) return;
    media.selected = index;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(media.list); ++i) {
        lv_obj_t *child = lv_obj_get_child(media.list, i);
        if (child == button) lv_obj_add_state(child, LV_STATE_CHECKED);
        else lv_obj_clear_state(child, LV_STATE_CHECKED);
    }
    if (!media.choosing_binding) set_media_repeat(!media.once[media.selected]);
    set_button_enabled(media.play, media.choosing_binding);
}

static void render_media_list(bool preserve_selection)
{
    lv_anim_del(media.list, surface_opacity);
    surface_opacity(media.list, LV_OPA_COVER);
    lv_obj_clean(media.list);
    media.row_armed = false;
    lv_obj_scroll_to_y(media.list, 0, LV_ANIM_OFF);
    const size_t selected = preserve_selection ? media.selected : SIZE_MAX;
    media.selected = SIZE_MAX;
    set_button_enabled(media.play, false);
    if (media.output_sheet) return;
    if (media.showing_playlists) {
        lv_obj_add_state(media.playlists, LV_STATE_CHECKED);
        lv_obj_clear_state(media.scenes, LV_STATE_CHECKED);
    } else {
        lv_obj_add_state(media.scenes, LV_STATE_CHECKED);
        lv_obj_clear_state(media.playlists, LV_STATE_CHECKED);
    }
    size_t matched = 0;
    if (media.cached) {
        const char *suffix = media.showing_playlists ? ".pl" : ".scn";
        for (size_t i = 0; i < media.catalogue.count; ++i) {
            const char *raw = media.catalogue.files[i];
            const char *extension = strrchr(raw, '.');
            if (!extension || strcmp(extension, suffix) != 0) continue;
            if (matched++ / MEDIA_PAGE_SIZE != media.page) continue;
            char name[PIXLITE_MEDIA_NAME_BYTES];
            const size_t length = (size_t)(extension - raw);
            memcpy(name, raw, length);
            name[length] = 0;
            lv_obj_t *button = panel_button(media.list, 448, 48);
            lv_obj_set_style_pad_top(button, 2, 0);
            lv_obj_set_style_pad_bottom(button, 2, 0);
            lv_obj_set_style_pad_left(button, 14, 0);
            lv_obj_set_style_border_color(button, lv_color_hex(interface_accent), LV_STATE_CHECKED);
            lv_obj_t *label = lv_label_create(button);
            const lv_coord_t name_width = media.choosing_binding ? 412 : 304;
            lv_point_t name_size;
            // Measure the original name before LVGL replaces overflow with dots.
            lv_txt_get_size(&name_size, name, lv_obj_get_style_text_font(label, 0),
                lv_obj_get_style_text_letter_space(label, 0), lv_obj_get_style_text_line_space(label, 0),
                name_width, LV_TEXT_FLAG_NONE);
            lv_obj_set_size(label, name_width, LV_MIN(name_size.y, 40));
            lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
            lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
            lv_obj_update_layout(label);
            lv_label_set_text(label, name);
            if (!media.choosing_binding) {
                for (unsigned action = 0; action < 2; ++action) {
                    lv_obj_t *control = panel_button(button, 44, 44);
                    lv_obj_set_pos(control, 320 + action * 52, 0);
                    lv_obj_set_style_border_width(control, 0, 0);
                    lv_obj_clear_flag(control, LV_OBJ_FLAG_EVENT_BUBBLE);
                    const bool usable = media.ready && !media.loading;
                    lv_obj_center(panel_image(control, action ? &art_play : &art_replay,
                        usable && (action || !media.once[i]) ? interface_accent : PANEL_MUTED));
                    if (!action && media.once[i]) {
                        lv_obj_t *one = lv_label_create(control);
                        lv_label_set_text_static(one, "1");
                        lv_obj_set_style_text_font(one, panel_font(12), 0);
                        lv_obj_align(one, LV_ALIGN_TOP_RIGHT, -2, -2);
                    }
                    set_button_enabled(control, usable);
                    lv_obj_add_event_cb(control, media_row_action, LV_EVENT_ALL, (void *)(uintptr_t)(i * 2 + action));
                }
            }
            if (media.ready) {
                lv_obj_add_event_cb(button, select_media, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
                if (i == selected) {
                    lv_obj_add_state(button, LV_STATE_CHECKED);
                    media.selected = i;
                }
            }
            else {
                lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_opa(button, LV_OPA_60, 0);
            }
        }
        if (matched) {
            lv_label_set_text_fmt(media.status, "%sPage %u of %u", media.ready ? "" : "Cached: ", (unsigned)media.page + 1,
                (unsigned)((matched + MEDIA_PAGE_SIZE - 1) / MEDIA_PAGE_SIZE));
        } else {
            lv_label_set_text_static(media.status, media.ready
                ? (media.showing_playlists ? "No visible playlists" : "No visible scenes")
                : (media.showing_playlists ? "Cached: no playlists" : "Cached: no scenes"));
        }
    }
    if (!matched) {
        lv_obj_t *empty = lv_label_create(media.list);
        lv_obj_set_width(empty, 432);
        lv_label_set_long_mode(empty, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(empty, lv_color_hex(PANEL_MUTED), 0);
        lv_obj_set_style_pad_top(empty, 56, 0);
        lv_label_set_text_static(empty, media.cached && media.ready
            ? (media.showing_playlists ? "No visible playlists" : "No visible scenes") : "Unverified");
    }
    set_button_enabled(media.previous, media.page > 0 && media.cached);
    set_button_enabled(media.next, (media.page + 1) * MEDIA_PAGE_SIZE < matched);
    set_button_enabled(media.play, media.choosing_binding && media.selected != SIZE_MAX);
}

static void show_media_diagnostics(void)
{
    const pixlite_statistics_t *s = &media.statistics;
    char temperature[24] = "Unavailable", cpu[24] = "Unavailable";
    if (s->has_temperature) snprintf(temperature, sizeof(temperature), "%.5g C", s->temperature);
    if (s->has_cpu) snprintf(cpu, sizeof(cpu), "%.4g%%", s->cpu);
    char text[576];
    const int header = snprintf(text, sizeof(text),
        "Reported IPv4  %s\nSubnet mask  %s\nGateway  %s\nTemperature  %s\nCPU  %s\nEthernet ports\n",
        s->address[0] ? s->address : "Unavailable", s->netmask[0] ? s->netmask : "Unavailable",
        s->gateway[0] ? s->gateway : "Unavailable", temperature, cpu);
    if (header < 0 || (size_t)header >= sizeof(text)) return;
    size_t used = (size_t)header;
    if (!s->port_count) snprintf(text + used, sizeof(text) - used, "Unavailable");
    for (size_t i = 0; i < s->port_count; ++i) {
        const pixlite_port_statistics_t *port = &s->ports[i];
        char details[32] = "";
        if (port->link_up && port->speed) snprintf(details, sizeof(details), "  %u Mbps", (unsigned)port->speed);
        const char *duplex = port->link_up && port->has_duplex ? (port->full_duplex ? "  Full duplex" : "  Half duplex") : "";
        const int count = snprintf(text + used, sizeof(text) - used, "%s%u. %s%s%s", i ? "\n" : "", (unsigned)i + 1,
            !port->has_link ? "Unavailable" : port->link_up ? "Up" : "Down", details, duplex);
        if (count < 0 || (size_t)count >= sizeof(text) - used) return;
        used += (size_t)count;
    }
    lv_label_set_text(media.diagnostic_text, text);
    media.diagnostic_valid = true;
}

static lv_obj_t *power_label(const char *text, int x, int y)
{
    lv_obj_t *label = lv_label_create(media.power.readings);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, x, y);
    return label;
}

static const char *power_fuse_label(pixlite_fuse_state_t state, bool electronic)
{
    switch (state) {
    case PIXLITE_FUSE_ACTIVE: return electronic ? "Output active" : "Fuse OK";
    case PIXLITE_FUSE_INACTIVE: return "Output inactive";
    case PIXLITE_FUSE_NO_BANK_POWER: return "No bank power";
    case PIXLITE_FUSE_OVERCURRENT: return "Overcurrent trip";
    case PIXLITE_FUSE_BLOWN: return "Fuse blown";
    default: return "Fuse unavailable";
    }
}

static void draw_power_bars(lv_event_t *event)
{
    if (!media.power.valid) return;
    const pixlite_power_t *power = &media.power.snapshot;
    const unsigned per_page = power->capability.ports <= 4 ? 4 : 3;
    const unsigned first = media.power.page * per_page;
    lv_area_t bounds;
    lv_obj_get_coords(media.power.readings, &bounds);
    lv_draw_rect_dsc_t rectangle;
    lv_draw_rect_dsc_init(&rectangle);
    rectangle.bg_opa = LV_OPA_COVER;
    for (unsigned i = first; i < power->capability.ports && i < first + per_page; ++i) {
        const pixlite_power_reading_t reading = power->ports[i].current_ma;
        if (!reading.known) continue;
        const unsigned ma = reading.value;
        lv_area_t bar = {.x1 = bounds.x1 + 24, .y1 = bounds.y1 + 136 + (int)(i - first) * 52};
        bar.x2 = bar.x1 + 143;
        bar.y2 = bar.y1 + 9;
        rectangle.bg_color = lv_color_hex(0x364047);
        rectangle.bg_opa = LV_OPA_COVER;
        rectangle.border_width = 0;
        lv_draw_rect(lv_event_get_draw_ctx(event), &rectangle, &bar);
        const unsigned width = (ma > 7000 ? 7000 : ma) * 144u / 7000u;
        if (width) {
            bar.x2 = bar.x1 + (int)width - 1;
            rectangle.border_width = 0;
            rectangle.bg_color = lv_color_hex(ma >= 6300 ? 0xec5c58 : ma >= 4900 ? 0xe3aa4e : 0x45b87a);
            lv_draw_rect(lv_event_get_draw_ctx(event), &rectangle, &bar);
        }
        if (ma > 7000) {
            bar.x1 -= 2;
            bar.x2 += 2;
            bar.y1 -= 2;
            bar.y2 += 2;
            rectangle.bg_opa = LV_OPA_TRANSP;
            rectangle.border_width = 1;
            rectangle.border_color = lv_color_hex(0xec5c58);
            lv_draw_rect(lv_event_get_draw_ctx(event), &rectangle, &bar);
        }
    }
}

static void render_media_power(void)
{
    const pixlite_power_t *power = &media.power.snapshot;
    const unsigned ports = power->capability.ports, banks = power->capability.banks;
    const unsigned per_page = ports <= 4 ? 4 : 3;
    const unsigned first = media.power.page * per_page;
    lv_obj_clean(media.power.readings);
    bool have_current = true, have_watts = power->capability.port_voltage;
    unsigned milliamps = 0;
    double watts = 0;
    for (unsigned i = 0; i < ports; ++i) {
        const pixlite_power_port_t *port = &power->ports[i];
        have_current &= port->current_ma.known;
        have_watts &= port->current_ma.known && port->voltage_mv.known;
        milliamps += port->current_ma.value;
        watts += (double)port->current_ma.value * port->voltage_mv.value / 1000000.0;
    }
    char text[80], summary[224], amps[24] = "Unavailable", power_text[24] = "Unavailable";
    if (have_current) snprintf(amps, sizeof(amps), "%.2f A", milliamps / 1000.0);
    if (have_watts) snprintf(power_text, sizeof(power_text), "%.2f W", watts);
    size_t summary_used = (size_t)snprintf(summary, sizeof(summary), "Current: %s    Power: %s\n", amps, power_text);
    const bool shared_bank = banks == 1 || (banks == 2 && power->bank_mv[0].known && power->bank_mv[1].known &&
        power->bank_mv[0].value == power->bank_mv[1].value);
    for (unsigned i = 0; i < (shared_bank ? 1u : banks); ++i) {
        const pixlite_power_reading_t bank = power->bank_mv[i];
        char volts[24] = "Unavailable";
        if (bank.known) snprintf(volts, sizeof(volts), "%.2f V", bank.value / 1000.0);
        if (shared_bank) snprintf(text, sizeof(text), "Bank voltage: %s", volts);
        else snprintf(text, sizeof(text), "B%u voltage: %s", i + 1, volts);
        summary_used += (size_t)snprintf(summary + summary_used, sizeof(summary) - summary_used, "%s\n", text);
    }
    snprintf(summary + summary_used, sizeof(summary) - summary_used, "%sPixel port current (0 to 7 A scale)",
        banks ? "" : "Bank voltage: Unavailable\n");
    lv_obj_t *summary_label = power_label(summary, 0, 0);
    lv_obj_set_style_text_line_space(summary_label, 8, 0);
    char port_text[320] = "";
    size_t port_used = 0;
    for (unsigned i = first; i < ports && i < first + per_page; ++i) {
        const pixlite_power_port_t *port = &power->ports[i];
        strcpy(amps, "Unavailable");
        if (port->current_ma.known) snprintf(amps, sizeof(amps), "%.2f A", port->current_ma.value / 1000.0);
        port_used += (size_t)snprintf(port_text + port_used, sizeof(port_text) - port_used, "%s%u.  %s    %s",
            i == first ? "" : "\n", i + 1, amps, power_fuse_label(port->fuse, power->capability.electronic_fuse));
    }
    lv_obj_t *port_label = power_label(port_text, 0, 112);
    lv_obj_set_style_text_line_space(port_label, 36, 0);
    set_button_enabled(media.power.previous, first != 0);
    set_button_enabled(media.power.next, first + per_page < ports);
    if (ports > per_page) {
        lv_obj_clear_flag(media.power.previous, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(media.power.next, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(media.power.message, "Page %u of %u", media.power.page + 1, (ports + per_page - 1) / per_page);
    } else lv_label_set_text_static(media.power.message, "");
}

static void update_intensity_selection(void)
{
    const unsigned selected = lv_dropdown_get_selected(media.intensity.output);
    if (!media.intensity.valid || selected >= media.intensity.count) return;
    const pixlite_intensity_output_t *output = &media.intensity.snapshot.outputs[media.intensity.outputs[selected]];
    const unsigned percent = (output->programmed_factor * 100u + 127u) / 255u;
    lv_label_set_text_fmt(media.intensity.readback, "%s programmed priority\nLive %u/255   Programmed %u/255",
        output->high_priority ? "High" : "Low", (unsigned)output->live_factor, (unsigned)output->programmed_factor);
    lv_slider_set_value(media.intensity.slider, percent, LV_ANIM_OFF);
    lv_label_set_text_fmt(media.intensity.requested, "Requested %u%%", percent);
    set_button_enabled(media.intensity.release, output->high_priority);
}

static void show_media_intensity(void)
{
    char labels[PIXLITE_INTENSITY_OUTPUTS * 8] = "";
    size_t used = 0;
    media.intensity.count = 0;
    for (unsigned i = 0; i < PIXLITE_INTENSITY_OUTPUTS; ++i) {
        if (!media.intensity.snapshot.outputs[i].present) continue;
        const int length = snprintf(labels + used, sizeof(labels) - used, "%s%s", used ? "\n" : "", intensity_outputs[i]);
        if (length < 0 || (size_t)length >= sizeof(labels) - used) return;
        used += (size_t)length;
        media.intensity.outputs[media.intensity.count++] = i;
    }
    if (!media.intensity.count) return;
    lv_dropdown_set_options(media.intensity.output, labels);
    lv_dropdown_set_selected(media.intensity.output, 0);
    media.intensity.valid = true;
    set_button_enabled(media.intensity.output, true);
    set_button_enabled(media.intensity.slider, true);
    set_button_enabled(media.intensity.apply, true);
    lv_label_set_text_static(media.intensity.message, "");
    update_intensity_selection();
}

static void reconcile_cue_media(const profile_controller_t *controller,
    const pixlite_native_catalogue_t *catalogue, unsigned generation)
{
    if (catalogue->state != PIXLITE_CATALOGUE_COMPLETE) return;
    bool changed = false;
    if (cue_ui->media_generation != generation) {
        changed = memchr(cue_ui->media_missing, 1, sizeof(cue_ui->media_missing)) != NULL;
        memset(cue_ui->media_missing, 0, sizeof(cue_ui->media_missing));
        memset(cue_ui->group_missing,0,sizeof(cue_ui->group_missing));
        cue_ui->media_generation = generation;
    }
    for (size_t i = 0; i < cue_ui->profile.playback_count; ++i) {
        const profile_cue_playback_t *binding = &cue_ui->profile.playback[i];
        if (binding->mode >= PROFILE_CUE_LIVE) continue;
        const profile_group_t *group = panel_profile_cue_group(&cue_ui->profile,binding->slot);
        size_t member = 0;
        while (member < cue_ui->profile.controller_count && strcmp(cue_ui->profile.controllers[member].mac,controller->mac)) ++member;
        if (group ? member == cue_ui->profile.controller_count || !(group->members & (1u << member)) : strcmp(binding->mac,controller->mac)) continue;
        const char *selected = group ? cue_ui->profile.group_files[binding->slot][member] : binding->file;
        bool missing = true;
        for (size_t file = 0; file < catalogue->count; ++file) {
            if (strcmp(selected, catalogue->files[file]) == 0) {
                missing = false;
                break;
            }
        }
        if (group) {
            if (missing) cue_ui->group_missing[binding->slot] |= 1u << member;
            else cue_ui->group_missing[binding->slot] &= ~(1u << member);
            missing = (cue_ui->group_missing[binding->slot] & group->members) == group->members;
        }
        if (!group) {
            bool hidden = false;
            for (size_t file = PIXLITE_MAX_MEDIA - catalogue->hidden_count; missing && file < PIXLITE_MAX_MEDIA; ++file) {
                if (strcmp(selected, catalogue->files[file]) == 0) {
                    hidden = true;
                    break;
                }
            }
            cue_ui->media_hidden[binding->slot] = hidden;
        }
        if (cue_ui->media_missing[binding->slot] != missing) {
            cue_ui->media_missing[binding->slot] = missing;
            changed = true;
        }
    }
    if (changed) {
        wait_for_pointer_release();
        render_cue_page();
    }
}

/* Use the existing status samples, never a tap or the last command receipt.
 * An external trigger can change playback while this page is still open. */
enum { PLAYBACK_FRESH_MS = 10000 };
_Static_assert(PROFILE_MAX_PAGES * PROFILE_MAX_CUES <= 64, "Cue mask capacity");

static uint64_t playing_cue_slots(int64_t now)
{
    const panel_profile_t *profile = &cue_ui->profile;
    if (panel_demo_enabled() || observer.link_down || observer.revision != profile->revision ||
        observer.revision != panel_profile_revision() || observer.generation != profile_auth_generation()) return 0;
    uint16_t playing = 0;
    for (size_t i = 0; i < observer.state.count; ++i) {
        const pixlite_status_t *status = &observer.playback[i].status;
        const int64_t age = now - observer.playback[i].read_at;
        if (age >= 0 && age < PLAYBACK_FRESH_MS && status->mode && !strcmp(status->mode, "playback") &&
            status->operation && !strcmp(status->operation, "File") && status->file[0] &&
            !status->paused && !status->has_error && !panel_observer_blocks_control(&observer.state, i) &&
            panel_observer_connection(&observer.state, i, now) == PANEL_CONNECTION_ONLINE) playing |= 1u << i;
    }
    uint64_t slots = 0;
    for (size_t b = 0; playing && b < profile->playback_count; ++b) {
        const profile_cue_playback_t *cue = &profile->playback[b];
        if (cue->mode > PROFILE_CUE_FILE_LOOP) continue;
        const profile_group_t *group = panel_profile_cue_group(profile, cue->slot);
        // Partial group success is reported in Last action, never as full playback.
        if (group && (!group->members || (playing & group->members) != group->members)) continue;
        uint16_t matched = 0;
        for (size_t i = 0; i < profile->controller_count; ++i) {
            if (!(playing & (1u << i))) continue;
            if (group ? !(group->members & (1u << i)) : strcmp(cue->mac, profile->controllers[i].mac)) continue;
            const char *file = group ? profile->group_files[cue->slot][i] : cue->file;
            const pixlite_status_t *sample = &observer.playback[i].status;
            const bool loop = cue->mode == PROFILE_CUE_FILE_LOOP;
            if (!strcmp(file, sample->file) && (!sample->has_continuous || sample->continuous == loop) &&
                (!sample->has_count || sample->count == (loop ? 0 : 1))) matched |= 1u << i;
        }
        if (matched && (!group || matched == group->members)) slots |= UINT64_C(1) << cue->slot;
    }
    return slots;
}

static void update_cue_connections(void)
{
    const int64_t now = esp_timer_get_time() / 1000;
    cue_ui->playing_slots = pixlite_playback_enabled() && pixlite_api_ready() ? playing_cue_slots(now) : 0;
    for (size_t slot = 0; slot < PROFILE_MAX_CUES; ++slot) {
        if (!cue_ui->buttons[slot] || !cue_ui->targets[slot]) continue;
        const profile_cue_playback_t *binding = panel_profile_cue_playback(&cue_ui->profile, cue_ui->index, slot);
        if (!binding) continue;
        const bool playing = (cue_ui->playing_slots & (UINT64_C(1) << binding->slot)) != 0;
        lv_obj_t *button = cue_ui->buttons[slot];
        const bool changed = !panel_demo_enabled() && playing != lv_obj_has_state(button, LV_STATE_CHECKED);
        if (changed) {
            if (playing) lv_obj_add_state(button, LV_STATE_CHECKED);
            else lv_obj_clear_state(button, LV_STATE_CHECKED);
            lv_obj_set_height(cue_ui->targets[slot], playing ? lv_font_get_line_height(panel_font(14)) : LV_SIZE_CONTENT);
        }
        const profile_group_t *group = panel_profile_cue_group(&cue_ui->profile,binding->slot);
        if (group) {
            const uint16_t available = available_group_members(group, binding->slot);
            if (playing) {
                if (changed) lv_label_set_text_fmt(cue_ui->targets[slot], panel_translate("Playing: %s"), group->name);
            } else lv_label_set_text(cue_ui->targets[slot], available == group->members ? group->name : "Group member unavailable");
            set_button_enabled(cue_ui->buttons[slot], panel_demo_enabled() || available != 0);
            continue;
        }
        for (size_t target = 0; target < cue_ui->profile.controller_count; ++target) {
            const profile_controller_t *controller = &cue_ui->profile.controllers[target];
            if (strcmp(binding->mac, controller->mac) != 0) continue;
            const bool current = observer.revision == cue_ui->profile.revision &&
                observer.generation == profile_auth_generation();
            const panel_connection_t phase = current ? panel_observer_connection(&observer.state, target, now)
                : PANEL_CONNECTION_UNVERIFIED;
            const char *label = phase == PANEL_CONNECTION_OFFLINE ? "Offline" :
                phase == PANEL_CONNECTION_RECONNECTING ? "Reconnecting" :
                phase == PANEL_CONNECTION_ACCESS ? "Credentials needed" : NULL;
            if (changed || cue_ui->connection_phase[slot] != (int)phase) {
                if (playing) lv_label_set_text_fmt(cue_ui->targets[slot], panel_translate("Playing: %s"), display_controller(controller));
                else if (label) lv_label_set_text_static(cue_ui->targets[slot], label);
                else lv_label_set_text(cue_ui->targets[slot], display_controller(controller));
                if (cue_ui->connection_phase[slot] >= 0) {
                    animate_surface(cue_ui->targets[slot], surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_FEEDBACK_MS, NULL);
                }
                cue_ui->connection_phase[slot] = phase;
            }
            set_button_enabled(cue_ui->buttons[slot], panel_demo_enabled() || !current || !panel_observer_blocks_control(&observer.state, target));
            break;
        }
    }
}

static void set_lights_label(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

static void update_lights_status(void)
{
    /* Allow a five-second read interval and one bounded read before expiring a sample. */
    if (!cue_ui->lights_status || colour_hides_cues) return;
    const profile_page_t *page = &cue_ui->profile.pages[cue_ui->index];
    const profile_cue_playback_t *on = is_lights_page(page) ?
        panel_profile_cue_playback(&cue_ui->profile, cue_ui->index, 0) : NULL;
    if (!on || !on->file[0] || panel_profile_cue_group(&cue_ui->profile, on->slot)) {
        lv_obj_add_flag(cue_ui->lights_status, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(cue_ui->lights_status, LV_OBJ_FLAG_HIDDEN);
    const unsigned generation = profile_auth_generation();
    const bool current = observer.revision == cue_ui->profile.revision &&
        observer.revision == panel_profile_revision() && observer.generation == generation && !panel_demo_enabled();
    const int64_t now = esp_timer_get_time() / 1000;
    const char *message = "Playback details unavailable";
    char named[PIXLITE_MEDIA_NAME_BYTES + 48];
    for (size_t target = 0; current && target < observer.state.count; ++target) {
        if (strcmp(on->mac, cue_ui->profile.controllers[target].mac) != 0) continue;
        const panel_connection_t connection = panel_observer_connection(&observer.state, target, now);
        const pixlite_status_t *status = &observer.playback[target].status;
        const int64_t age = now - observer.playback[target].read_at;
        if (connection == PANEL_CONNECTION_OFFLINE) message = "Controller offline";
        else if (connection == PANEL_CONNECTION_ACCESS) message = "Credentials needed";
        else if (connection == PANEL_CONNECTION_RECONNECTING ||
            (status->mode && (age < 0 || age >= PLAYBACK_FRESH_MS))) message = "Playback status stale";
        else if (connection == PANEL_CONNECTION_ONLINE && status->mode) {
            if (status->has_error) message = "Playback error";
            else if (strcmp(status->mode, "live") == 0) message = "Live";
            else if (status->file[0]) {
                char name[PIXLITE_MEDIA_NAME_BYTES];
                strcpy(name, status->file);
                char *extension = strrchr(name, '.');
                if (extension) *extension = '\0';
                const char *format = status->paused ? "Paused: %s" : "Playing: %s";
                snprintf(named, sizeof(named), panel_translate(format), name);
                set_lights_label(cue_ui->lights_status, named);
                message = NULL;
            } else if (status->operation && strcmp(status->operation, "Blank") == 0) message = "Blank";
        }
        break;
    }
    if (message) set_lights_label(cue_ui->lights_status, panel_translate(message));

    const bool missing = cue_ui->profile.revision == panel_profile_revision() &&
        cue_ui->media_generation == generation && cue_ui->media_missing[on->slot];
    if (missing) {
        const char *availability = cue_ui->media_hidden[on->slot] ? "Saved media unavailable" : missing_media_message(on->file);
        set_lights_label(cue_ui->lights_missing, panel_translate(availability));
        lv_obj_clear_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN);
    } else lv_obj_add_flag(cue_ui->lights_missing, LV_OBJ_FLAG_HIDDEN);
}

static bool observer_authorized(void *context)
{
    (void)context;
    return atomic_load(&observer.epoch) == observer.job.epoch &&
        panel_profile_revision() == observer.job.revision && profile_auth_generation() == observer.job.generation &&
        esp_timer_get_time() < observer.job.deadline;
}

static void observe_controller(void *context)
{
    (void)context;
    const pixlite_native_authority_t authority = {.revision = observer.job.revision,
        .generation = observer.job.generation, .authorized = observer_authorized, .background = true};
    observer.result = PIXLITE_VERIFY_BUSY;
    if (observer_authorized(NULL)) {
        if (observer.job.catalogue) {
            observer.catalogue = calloc(1, sizeof(*observer.catalogue));
            if (observer.catalogue) observer.result = pixlite_read_native_catalogue(&observer.job.controller, &authority, observer.catalogue);
        } else observer.result = pixlite_read_native_status(&observer.job.controller, &authority, &observer.status);
    }
    observer.finished_at = esp_timer_get_time() / 1000;
    atomic_store(&observer.done, true);
    vTaskDelete(NULL);
}

static void poll_controllers(void)
{
    const int64_t now = esp_timer_get_time() / 1000;
    const unsigned generation = profile_auth_generation();
    const bool enabled = pixlite_playback_enabled() && pixlite_api_ready();
    if (observer.revision != cue_ui->profile.revision || observer.generation != generation) {
        atomic_fetch_add(&observer.epoch, 1);
        panel_observer_reset(&observer.state, cue_ui->profile.controller_count);
        memset(observer.playback, 0, sizeof(observer.playback));
        observer.revision = cue_ui->profile.revision;
        observer.generation = generation;
        observer.link_down = false;
    }
    const bool link = board_ethernet_ch390_link_up();
    if (enabled && !link && !observer.link_down) {
        atomic_fetch_add(&observer.epoch, 1);
        panel_observer_disconnect(&observer.state, now);
        observer.link_down = true;
    } else if (link && observer.link_down) {
        panel_observer_wake(&observer.state, now);
        observer.link_down = false;
    }
    const unsigned credential_epoch = pixlite_native_credential_epoch();
    if (credential_epoch != observer.credential_epoch) {
        observer.credential_epoch = credential_epoch;
        panel_observer_wake(&observer.state, now);
    }
    const bool paused = !enabled || !link || devices_scanning() || media_is_open() || media.loading || cue_playback.pending ||
        cue_playback.running || panel_colour_ui_reading() || admin.saving || admin.verifying || admin_pixlites.screen ||
        network.screen || network.leased || network.adar_waiting;
    if (paused && !observer.paused && observer.running) {
        atomic_fetch_add(&observer.epoch, 1);
        pixlite_pause_background();
    }
    observer.paused = paused;
    if (observer.running && atomic_load(&observer.done) && !cue_ui->swipe.tracking) {
        observer.running = false;
        const bool current = observer.job.revision == observer.revision && observer.job.generation == observer.generation &&
            observer.job.revision == panel_profile_revision() && observer.job.epoch == atomic_load(&observer.epoch);
        const bool good = observer.result == PIXLITE_VERIFY_OK &&
            (observer.job.catalogue ? observer.catalogue && observer.catalogue->status.mode != NULL : observer.status.mode != NULL);
        const panel_observation_t result = !current || observer.result == PIXLITE_VERIFY_BUSY ? PANEL_OBSERVATION_DEFERRED :
            good ? PANEL_OBSERVATION_OK : (observer.result == PIXLITE_VERIFY_PASSWORD || observer.result == PIXLITE_VERIFY_OPERATOR)
            ? PANEL_OBSERVATION_ACCESS : PANEL_OBSERVATION_FAILED;
        if (current) {
            const size_t target = observer.job.target;
            panel_observer_finish(&observer.state, target, now, result, observer.job.catalogue);
            if (good) {
                observer.playback[target].status = observer.job.catalogue ? observer.catalogue->status : observer.status;
                observer.playback[target].read_at = observer.finished_at;
            }
            if (good && observer.catalogue && observer.catalogue->state == PIXLITE_CATALOGUE_COMPLETE &&
                !panel_observer_blocks_control(&observer.state, observer.job.target)) {
                reconcile_cue_media(&observer.job.controller, observer.catalogue, observer.generation);
            }
        } else if (observer.state.in_flight) {
            /* An interrupted current reservation must finish before another starts. */
            panel_observer_finish(&observer.state, observer.job.target, now, PANEL_OBSERVATION_DEFERRED, false);
        }
        free(observer.catalogue);
        observer.catalogue = NULL;
    }
    update_cue_connections();
    update_lights_status();
    update_device_connections();
    panel_observer_snapshot_t snapshot = {.revision = observer.revision, .generation = observer.generation,
        .published_at = esp_timer_get_time(), .count = observer.state.count, .playing_slots = cue_ui->playing_slots};
    for (size_t i = 0; i < snapshot.count; ++i) {
        memcpy(snapshot.controllers[i].mac, cue_ui->profile.controllers[i].mac, sizeof(snapshot.controllers[i].mac));
        snapshot.controllers[i].phase = panel_observer_connection(&observer.state, i, now);
        snapshot.controllers[i].blocked = panel_observer_blocks_control(&observer.state, i);
    }
    if (cue_ui->media_generation == observer.generation) memcpy(snapshot.missing_cues, cue_ui->media_missing, sizeof(snapshot.missing_cues));
    portENTER_CRITICAL(&observer_snapshot_lock);
    observer_snapshot = snapshot;
    portEXIT_CRITICAL(&observer_snapshot_lock);
    if (paused || observer.running || cue_ui->profile.revision != panel_profile_revision()) return;
    bool catalogue;
    const int target = panel_observer_next(&observer.state, now, &catalogue);
    if (target < 0) return;
    observer.job.controller = cue_ui->profile.controllers[target];
    observer.job.target = (size_t)target;
    observer.job.revision = observer.revision;
    observer.job.generation = observer.generation;
    observer.job.epoch = atomic_load(&observer.epoch);
    observer.job.deadline = esp_timer_get_time() + 5000000;
    observer.job.catalogue = catalogue;
    observer.status = (pixlite_status_t){0};
    observer.running = true;
    atomic_store(&observer.done, false);
    if (xTaskCreate(observe_controller, "panel-observer", CUE_PLAYBACK_STACK_BYTES, NULL, 1, NULL) != pdPASS) {
        observer.running = false;
        panel_observer_finish(&observer.state, (size_t)target, now, PANEL_OBSERVATION_DEFERRED, false);
    }
}

static void show_media_read_failure(lv_obj_t *message, pixlite_verify_result_t result, bool cached)
{
    const char *reason;
    if (!board_ethernet_ch390_link_up()) reason = "Ethernet disconnected. Check cable and refresh.";
    else if (!pixlite_playback_enabled()) reason = "Controller unavailable";
    else if (result == PIXLITE_VERIFY_UNAVAILABLE && !panel_services_http() && !pixlite_clock_ready()) reason = "Set the panel clock in browser Network.";
    else reason = panel_read_failure(result);
    if (cached) lv_label_set_text_fmt(message, "%s\nCached media only.", reason);
    else lv_label_set_text_static(message, reason);
}

static void finish_catalogue_read(bool current)
{
    pixlite_native_catalogue_t *pending = media.pending_catalogue;
    media.pending_catalogue = NULL;
    if (current) {
        const bool read = pending && media.result == PIXLITE_VERIFY_OK && board_ethernet_ch390_link_up();
        if (read) media.power_capable = pending->power.ports != 0;
        media.ready = read && pending->state == PIXLITE_CATALOGUE_COMPLETE;
        if (media.ready) {
            if (!media.cached || media.catalogue.count != pending->count ||
                memcmp(media.catalogue.files, pending->files, pending->count * sizeof(pending->files[0])))
                memset(media.once, 0, sizeof(media.once));
            media.catalogue = *pending;
            size_t playlists = 0;
            for (size_t index = 0; index < pending->count; ++index) {
                const char *extension = strrchr(pending->files[index], '.');
                if (extension && !strcmp(extension, ".pl")) ++playlists;
            }
            ESP_LOGI(TAG, "Native catalogue: %u scenes, %u playlists",
                (unsigned)(pending->count - playlists), (unsigned)playlists);
            media.cached = true;
            media.page = 0;
            reconcile_cue_media(&media.controller, &media.catalogue, media.generation);
        }
        if (read && !media.choosing_binding) show_media_mode(&pending->status);
        render_media_list(false);
        if (!media.ready) {
            const bool no_card = read && pending->state == PIXLITE_CATALOGUE_NO_CARD;
            if (no_card) lv_label_set_text_static(media.status, media.cached
                ? "No microSD card. Showing cached media." : "Controller has no microSD card");
            else if (read) lv_label_set_text_static(media.status, media.cached
                ? "Catalogue incomplete. Cached media only." : "Catalogue incomplete. Refresh when ready.");
            else show_media_read_failure(media.status, media.result, media.cached);
        }
    }
    free(pending);
}

static void poll_media(void)
{
    if (media_is_open() && ((media.choosing_binding && !media_user_allowed()) ||
        ((media.cached || media.last_mode || media.diagnostic_valid || media.intensity.valid || media.power_capable) &&
            !media_matches_profile()))) close_media();
    if (media.output_sheet && media.output_notice != media_connection_notice()) invalidate_media_mode();
    if (media.ready && !board_ethernet_ch390_link_up()) {
        media.ready = false;
        render_media_list(false);
        lv_label_set_text_static(media.status, "Ethernet disconnected. Showing cached media.");
    }
    if (media.diagnostic_valid && (!board_ethernet_ch390_link_up() ||
        !panel_readback_fresh(media.diagnostic_sampled_at, esp_timer_get_time()))) {
        media.diagnostic_valid = false;
        lv_label_set_text_static(media.diagnostic_text, board_ethernet_ch390_link_up()
            ? "Readings expired. Refresh for a new sample." : "Ethernet disconnected. Refresh after reconnecting.");
    }
    if (media.intensity.valid && (!board_ethernet_ch390_link_up() ||
        !panel_readback_fresh(media.intensity.sampled_at, esp_timer_get_time()))) {
        invalidate_media_intensity();
        lv_label_set_text_static(media.intensity.message, board_ethernet_ch390_link_up()
            ? "Readback expired. Refresh before applying." : "Ethernet disconnected. Refresh after reconnecting.");
    }
    if (media.power.valid && (!board_ethernet_ch390_link_up() || !media_power_fresh())) {
        clear_media_power();
        lv_label_set_text_static(media.power.message, "Readings unavailable. Refresh for a new sample.");
    }
    if (!media.loading || !atomic_load(&media.done)) return;
    media.loading = false;
    const bool open = media_is_open();
    const bool current = open && atomic_load(&media.epoch) == media.load_epoch && media_matches_profile();
    if (open) {
        set_button_enabled(media.target, true);
        update_output_controls();
    }
    if (!current) {
        if (media.read == MEDIA_READ_CATALOGUE) finish_catalogue_read(false);
        if (!open) return;
        if (media.read == MEDIA_READ_CATALOGUE) lv_label_set_text_static(media.status, "Refresh to read the catalogue");
        return;
    }
    if (media.read == MEDIA_READ_POWER) {
        if (media.result == PIXLITE_VERIFY_UNSUPPORTED) {
            media.power_capable = false;
            update_output_controls();
        }
        if (media.result == PIXLITE_VERIFY_OK && board_ethernet_ch390_link_up() && media_power_fresh()) {
            media.power.valid = true;
            media.power.page = 0;
            render_media_power();
        } else {
            if (media.result == PIXLITE_VERIFY_UNSUPPORTED)
                lv_label_set_text_static(media.power.message, "Powered-output monitoring unavailable on this controller");
            else show_media_read_failure(media.power.message, media.result, false);
        }
        return;
    }
    if (media.read == MEDIA_READ_DIAGNOSTICS) {
        if (media.diagnostics) {
            if (media.result == PIXLITE_VERIFY_OK && board_ethernet_ch390_link_up() &&
                panel_readback_fresh(media.diagnostic_sampled_at, esp_timer_get_time())) show_media_diagnostics();
            else show_media_read_failure(media.diagnostic_text, media.result, false);
        }
        return;
    }
    if (media.read == MEDIA_READ_INTENSITY) {
        if (media.intensity.sheet) {
            if (media.result == PIXLITE_VERIFY_OK && board_ethernet_ch390_link_up() &&
                panel_readback_fresh(media.intensity.sampled_at, esp_timer_get_time())) show_media_intensity();
            else show_media_read_failure(media.intensity.message, media.result, false);
        }
        return;
    }
    if (media.read == MEDIA_READ_MODE) {
        if (media.result == PIXLITE_VERIFY_OK) show_media_mode(&media.output_snapshot);
        else if (media.output_sheet) show_media_read_failure(media.output_status, media.result, false);
        return;
    }
    finish_catalogue_read(true);
}

static void start_media_read(media_read_t read)
{
    const size_t index = lv_dropdown_get_selected(media.target);
    if (!media_is_open() || network.leased || media.loading || !media_user_allowed() ||
        index >= cue_ui->profile.controller_count || cue_ui->profile.revision != panel_profile_revision() ||
        (read != MEDIA_READ_CATALOGUE && media.ready && !media_matches_profile())) return;
    const media_read_t visible = media.power.sheet ? MEDIA_READ_POWER : media.intensity.sheet ? MEDIA_READ_INTENSITY :
        media.diagnostics ? MEDIA_READ_DIAGNOSTICS : media.output_sheet ? MEDIA_READ_MODE : MEDIA_READ_CATALOGUE;
    if (read != visible) return;
    if (media.choosing_binding) admin.activity = lv_tick_get();
    lv_obj_t *message = media.power.sheet ? media.power.message : media.intensity.sheet ? media.intensity.message :
        media.diagnostics ? media.diagnostic_text : media.output_sheet ? media.output_status : media.status;
    if (read == MEDIA_READ_POWER) clear_media_power();
    else if (read == MEDIA_READ_INTENSITY) invalidate_media_intensity();
    else if (read == MEDIA_READ_DIAGNOSTICS) media.diagnostic_valid = false;
    else if (read == MEDIA_READ_MODE) lv_label_set_text_static(message, "");
    else {
        media.ready = false;
        if (media.catalogue_target != index || !media_matches_profile()) media.power_capable = false;
        if (!media.cached || media.catalogue_target != index || !media_matches_profile()) {
            media.cached = false;
            media.page = 0;
        }
        media.catalogue_target = index;
        render_media_list(false);
    }
    invalidate_media_mode();
    if (cue_playback.running) {
        lv_label_set_text_static(message, "Wait for the controller action, then refresh");
        return;
    }
    if (!pixlite_playback_enabled() || !board_ethernet_ch390_link_up()) {
        show_media_read_failure(message, PIXLITE_VERIFY_UNAVAILABLE, read == MEDIA_READ_CATALOGUE && media.cached);
        return;
    }
    media.read = read;
    media.controller = cue_ui->profile.controllers[index];
    media.revision = cue_ui->profile.revision;
    media.generation = profile_auth_generation();
    media.deadline = esp_timer_get_time() + PIXLITE_FOREGROUND_TIMEOUT_US;
    atomic_fetch_add(&media.epoch, 1);
    media.load_epoch = atomic_load(&media.epoch);
    atomic_store(&media.done, false);
    media.loading = true;
    set_button_enabled(media.target, false);
    if (read == MEDIA_READ_CATALOGUE) lv_label_set_text_static(message, media.cached
        ? "Refreshing cached media" : "Reading controller catalogue");
    else if (read == MEDIA_READ_DIAGNOSTICS) lv_label_set_text_static(message, "Reading controller diagnostics");
    else if (read == MEDIA_READ_INTENSITY) lv_label_set_text_static(message, "Reading controller intensity");
    else if (read == MEDIA_READ_POWER) lv_label_set_text_static(message, "Reading controller power and fuse status");
    update_output_controls();
    if (xTaskCreate(media_worker, "panel-media-read", CUE_PLAYBACK_STACK_BYTES, NULL, 2, NULL) != pdPASS) {
        media.loading = false;
        set_button_enabled(media.target, true);
        lv_label_set_text_static(message, read == MEDIA_READ_CATALOGUE && media.cached
            ? "Could not refresh. Showing cached media." : "Could not start controller read");
        update_output_controls();
    }
}

static void read_media(lv_event_t *event)
{
    (void)event;
    start_media_read(MEDIA_READ_CATALOGUE);
}

static void read_output_mode(lv_event_t *event)
{
    (void)event;
    start_media_read(MEDIA_READ_MODE);
}

static void read_media_diagnostics(lv_event_t *event)
{
    (void)event;
    start_media_read(MEDIA_READ_DIAGNOSTICS);
}

static void read_media_intensity(lv_event_t *event)
{
    (void)event;
    start_media_read(MEDIA_READ_INTENSITY);
}

static void show_media_picker(size_t index, bool choosing_binding)
{
    if (!operator_can_act() || index >= cue_ui->profile.controller_count ||
        panel_profile_revision() != cue_ui->profile.revision) return;
    char options[PROFILE_MAX_CONTROLLERS * (sizeof(media.controller.model) + sizeof(media.controller.ip) + 4)] = {0};
    size_t used = 0;
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i) {
        const profile_controller_t *controller = &cue_ui->profile.controllers[i];
        const int size = snprintf(options + used, sizeof(options) - used, "%s%s", i ? "\n" : "", display_controller(controller));
        if (size < 0 || (size_t)size >= sizeof(options) - used) return;
        used += (size_t)size;
    }
    lv_dropdown_set_options(media.target, options);
    lv_dropdown_set_selected(media.target, index);
    snprintf(operator_target, sizeof(operator_target), "%s", cue_ui->profile.controllers[index].mac);
    media.choosing_binding = choosing_binding;
    lv_label_set_text_static(media.title, choosing_binding ? "Choose cue media" : "Scenes & playlists");
    if (choosing_binding) { lv_obj_clear_flag(media.repeat, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(media.play, LV_OBJ_FLAG_HIDDEN); }
    else { lv_obj_add_flag(media.repeat, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(media.play, LV_OBJ_FLAG_HIDDEN); }
    lv_label_set_text_static(lv_obj_get_child(media.play, 0), choosing_binding ? "Use selection" : "Play");
    lv_obj_t *play_icon = lv_obj_get_child(media.play, 1);
    if (choosing_binding) lv_obj_add_flag(play_icon, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(play_icon, LV_OBJ_FLAG_HIDDEN);
    if (choosing_binding) lv_obj_add_flag(media.output, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(media.output, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(media.surface, LV_OBJ_FLAG_HIDDEN);
    enter_page(media.surface);
    if (media.loading) {
        lv_label_set_text_static(media.status, "Waiting for previous catalogue read");
        return;
    }
    read_media(NULL);
}

static void show_media(size_t index)
{
    show_media_picker(index, false);
}

static void open_cue_media_picker(size_t index)
{
    if (!admin_cue_editable() || admin.removal.screen != NULL || media_is_open() ||
        admin.revision != panel_profile_revision() ||
        lv_obj_has_state(admin.choose_binding, LV_STATE_DISABLED)) return;
    if (index >= cue_ui->profile.controller_count) return;
    const char *extension = strrchr(admin.binding_draft.file, '.');
    media.operator_playlists = media.showing_playlists;
    media.operator_loop = media.loop;
    media.showing_playlists = extension && strcmp(extension, ".pl") == 0;
    set_media_repeat(!admin.binding_draft.file[0] || admin.binding_draft.mode == PROFILE_CUE_FILE_LOOP);
    admin.activity = lv_tick_get();
    show_media_picker(index, true);
}

enum { DEVICES_PAGE_SIZE = 4 };
static struct {
    lv_obj_t *open, *surface, *list, *previous, *next, *status, *refresh, *scan_status;
    lv_obj_t *addresses[DEVICES_PAGE_SIZE];
    int phases[DEVICES_PAGE_SIZE];
    size_t page;
    adar_roster_t found, pending;
    bool scanning, scanned, admin_scan;
    atomic_bool done;
    esp_err_t scan_result, pending_result;
} devices;

static bool devices_scanning(void) { return devices.scanning; }

static bool saved_device(const char *mac)
{
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i)
        if (strcmp(mac, cue_ui->profile.controllers[i].mac) == 0) return true;
    return false;
}

static size_t device_row_count(void)
{
    size_t count = cue_ui->profile.controller_count;
    for (size_t i = 0; i < devices.found.count; ++i)
        if (!saved_device(devices.found.rows[i].mac)) ++count;
    return count;
}

static void scan_device_roster(void *context)
{
    (void)context;
    pixlite_pause_background();
    for (unsigned attempt = 0; pixlite_background_active() && attempt < 200; ++attempt)
        vTaskDelay(pdMS_TO_TICKS(10));
    devices.pending_result = ESP_ERR_INVALID_STATE;
    if (!pixlite_background_active() && panel_network_reserve()) {
        devices.pending_result = adar_discover_roster(&devices.pending);
        panel_network_release();
    }
    atomic_store(&devices.done, true);
    vTaskDelete(NULL);
}

static void clear_device_rows(void)
{
    lv_obj_clean(devices.list);
    memset(devices.addresses, 0, sizeof(devices.addresses));
}

static void sync_devices_button(void)
{
    if (devices.open) {
        if (cue_ui->profile.controller_count > 1) lv_obj_clear_flag(devices.open, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(devices.open, LV_OBJ_FLAG_HIDDEN);
    }
    if (colour_button) {
        if (cue_ui->profile.colour_page_enabled) lv_obj_clear_flag(colour_button, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(colour_button, LV_OBJ_FLAG_HIDDEN);
    }
    sync_navigation();
}

static void release_device_scan_controls(void)
{
    if (devices.refresh) lv_obj_del(devices.refresh);
    if (devices.scan_status) lv_obj_del(devices.scan_status);
    devices.refresh = devices.scan_status = NULL;
}

static void close_devices(void)
{
    if (lv_obj_has_flag(devices.surface, LV_OBJ_FLAG_HIDDEN)) return;
    wait_for_pointer_release();
    lv_anim_del(devices.surface, page_heading_opacity);
    lv_anim_del(devices.surface, surface_opacity);
    lv_obj_add_flag(devices.surface, LV_OBJ_FLAG_HIDDEN);
    clear_device_rows();
    release_device_scan_controls();
}

static void device_browse(lv_event_t *event)
{
    const size_t target = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (!operator_can_act() || target >= cue_ui->profile.controller_count || cue_ui->profile.revision != panel_profile_revision()) return;
    wait_for_pointer_release();
    /* Keep the roster page, but release its covered rows before allocating media and monitoring. */
    clear_device_rows();
    release_device_scan_controls();
    show_media(target);
}

static void update_device_connections(void)
{
    const int64_t now = esp_timer_get_time() / 1000;
    for (size_t row = 0; row < DEVICES_PAGE_SIZE; ++row) {
        const size_t target = devices.page * DEVICES_PAGE_SIZE + row;
        if (!devices.addresses[row] || target >= cue_ui->profile.controller_count) continue;
        const bool current = observer.revision == cue_ui->profile.revision && observer.generation == profile_auth_generation();
        const panel_connection_t phase = current ? panel_observer_connection(&observer.state, target, now) : PANEL_CONNECTION_UNVERIFIED;
        if (devices.phases[row] == (int)phase) continue;
        const char *label = phase == PANEL_CONNECTION_OFFLINE ? "Offline" :
            phase == PANEL_CONNECTION_RECONNECTING ? "Reconnecting" :
            phase == PANEL_CONNECTION_ACCESS ? "Credentials needed" :
            phase == PANEL_CONNECTION_ONLINE ? "Online" : "Unverified";
        const profile_controller_t *saved = &cue_ui->profile.controllers[target];
        const profile_controller_t *changed = NULL;
        for (size_t i = 0; i < devices.found.count; ++i) {
            const profile_controller_t *seen = &devices.found.rows[i];
            if (!strcmp(saved->mac, seen->mac) && strcmp(saved->ip, seen->ip)) changed = seen;
        }
        if (changed) lv_label_set_text_fmt(devices.addresses[row],
            phase == PANEL_CONNECTION_OFFLINE ? "Offline. New address (%s)" : "New address (%s)", changed->ip);
        else lv_label_set_text_static(devices.addresses[row], label);
        if (devices.phases[row] >= 0) animate_surface(devices.addresses[row], surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_FEEDBACK_MS, NULL);
        devices.phases[row] = phase;
    }
}

static void refresh_devices(lv_event_t *event);

static void ensure_device_scan_controls(void)
{
    if (devices.refresh) return;
    devices.refresh = menu_button(devices.surface, "Refresh", 104, 44);
    lv_obj_align(devices.refresh, LV_ALIGN_TOP_RIGHT, -124, 4);
    lv_obj_add_event_cb(devices.refresh, refresh_devices, LV_EVENT_SHORT_CLICKED, NULL);
    devices.scan_status = lv_label_create(devices.surface);
    lv_obj_set_style_text_font(devices.scan_status, panel_font(14), 0);
    lv_obj_align(devices.scan_status, LV_ALIGN_TOP_LEFT, 16, 340);
}

static void render_devices(void)
{
    const size_t saved = cue_ui->profile.controller_count, count = device_row_count();
    const size_t pages = count ? (count + DEVICES_PAGE_SIZE - 1) / DEVICES_PAGE_SIZE : 1;
    if (devices.page >= pages) devices.page = pages - 1;
    const size_t first = devices.page * DEVICES_PAGE_SIZE;
    clear_device_rows();
    ensure_device_scan_controls();
    memset(devices.phases, -1, sizeof(devices.phases));
    for (size_t i = first; i < saved && i - first < DEVICES_PAGE_SIZE; ++i) {
        const profile_controller_t *controller = &cue_ui->profile.controllers[i];
        lv_obj_t *button = panel_button(devices.list, 448, 58);
        lv_obj_t *name = lv_label_create(button);
        panel_caption(name, display_controller(controller), 372);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 14, 7);
        lv_obj_t *address = lv_label_create(button);
        devices.addresses[i - first] = address;
        lv_obj_set_style_text_font(address, panel_font(14), 0);
        lv_obj_set_style_text_color(address, lv_color_hex(PANEL_MUTED), 0);
        lv_label_set_text_static(address, "Unverified");
        lv_obj_align(address, LV_ALIGN_TOP_LEFT, 14, 32);
        lv_obj_align(panel_image(button, &art_chevron_right, PANEL_MUTED), LV_ALIGN_RIGHT_MID, -14, 0);
        lv_obj_add_event_cb(button, device_browse, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
    }
    for (size_t i = 0, row = saved; i < devices.found.count; ++i) {
        const profile_controller_t *device = &devices.found.rows[i];
        if (saved_device(device->mac)) continue;
        if (row >= first + DEVICES_PAGE_SIZE) break;
        if (row++ < first) continue;
        lv_obj_t *tile = panel_button(devices.list, 448, 58);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *name = lv_label_create(tile);
        panel_caption(name, device->model, 416);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 14, 7);
        lv_obj_t *address = lv_label_create(tile);
        lv_obj_set_style_text_font(address, panel_font(14), 0);
        lv_obj_set_style_text_color(address, lv_color_hex(PANEL_MUTED), 0);
        lv_label_set_text_fmt(address, "Not added (%s)", device->ip);
        lv_obj_align(address, LV_ALIGN_TOP_LEFT, 14, 32);
    }
    update_device_connections();
    lv_label_set_text_fmt(devices.status, "Page %u of %u", (unsigned)devices.page + 1, (unsigned)pages);
    const char *scan = devices.scanning ? "Finding controllers..." :
        !devices.scanned ? "Refresh to find controllers." :
        devices.scan_result != ESP_OK ? "Scan unavailable. Saved devices retained." :
        !devices.found.count ? "No controllers replied." : "To add a controller, open Admin > PixLites.";
    lv_label_set_text_static(devices.scan_status, scan);
    set_button_enabled(devices.refresh, !devices.scanning);
    set_button_enabled(devices.previous, first > 0);
    set_button_enabled(devices.next, first + DEVICES_PAGE_SIZE < count);
}

static void restore_devices(void)
{
    if (devices.surface && !lv_obj_has_flag(devices.surface, LV_OBJ_FLAG_HIDDEN) && !media_is_open() &&
        cue_ui->profile.revision == panel_profile_revision() && lv_obj_get_child_cnt(devices.list) == 0) render_devices();
}

static void devices_page(lv_event_t *event)
{
    if (!operator_can_act()) return;
    if (lv_event_get_target(event) == devices.next) {
        if ((devices.page + 1) * DEVICES_PAGE_SIZE >= device_row_count()) return;
        ++devices.page;
    } else {
        if (!devices.page) return;
        --devices.page;
    }
    render_devices();
}

static bool start_device_scan(bool from_admin)
{
    if (devices.scanning || cue_playback.running || cue_playback.pending) return false;
    devices.scanning = true;
    devices.admin_scan = from_admin;
    atomic_store(&devices.done, false);
    if (xTaskCreate(scan_device_roster, "panel-discovery", 4096, NULL, 1, NULL) != pdPASS) {
        devices.scanning = false;
        return false;
    }
    return true;
}

static bool admin_pixlites_current(void)
{
    return admin_pixlites.screen && admin_session_active() && admin.revision == admin_snapshot->revision &&
        admin.revision == panel_profile_revision() && !network.leased && !network.running;
}

static void close_admin_pixlites(void)
{
    if (!admin_pixlites.screen) return;
    lv_dropdown_close(admin_pixlites.choice);
    lv_obj_del(admin_pixlites.screen);
    admin_pixlites.screen = NULL;
}

static void back_from_admin_pixlites(lv_event_t *event)
{
    (void)event;
    if (!admin_pixlites.screen || admin.saving) return;
    close_admin_pixlites();
    show_admin_menu();
}

static void clear_admin_pixlite_choices(const char *message)
{
    admin_pixlites.choices.count = 0;
    lv_dropdown_close(admin_pixlites.choice);
    lv_dropdown_set_options_static(admin_pixlites.choice, "Choose a discovered PixLite");
    lv_obj_add_state(admin_pixlites.choice, LV_STATE_DISABLED);
    set_button_enabled(admin_pixlites.add, false);
    lv_label_set_text_static(lv_obj_get_child(admin_pixlites.add, 0), "Add PixLite");
    lv_label_set_text_static(admin_pixlites.message, message);
}

static void scan_admin_pixlites(lv_event_t *event)
{
    (void)event;
    if (!admin_pixlites_current() || admin.saving || devices.scanning) return;
    admin.activity = lv_tick_get();
    uint32_t address, mask;
    if (!board_ethernet_ch390_link_up()) {
        clear_admin_pixlite_choices("Connect an Ethernet cable");
        return;
    }
    if (!panel_network_eth_ipv4(&address, &mask)) {
        clear_admin_pixlite_choices("Waiting for an Ethernet address");
        return;
    }
    if (start_device_scan(true)) {
        clear_admin_pixlite_choices("Finding PixLites on Ethernet...");
        set_button_enabled(admin_pixlites.scan, false);
    } else {
        clear_admin_pixlite_choices("Could not start discovery. Try again.");
    }
}

static size_t saved_admin_pixlite(const profile_controller_t *found)
{
    for (size_t index = 0; index < admin_snapshot->controller_count; ++index) {
        if (!strcmp(admin_snapshot->controllers[index].mac, found->mac)) return index;
    }
    return SIZE_MAX;
}

static const profile_controller_t *chosen_admin_pixlite(void)
{
    const unsigned selected = lv_dropdown_get_selected(admin_pixlites.choice);
    return selected > 0 && selected <= admin_pixlites.choices.count
        ? &admin_pixlites.choices.rows[selected - 1] : NULL;
}

static void choose_admin_pixlite(lv_event_t *event)
{
    (void)event;
    if (!admin_pixlites_current() || admin.saving || devices.scanning) return;
    admin.activity = lv_tick_get();
    const profile_controller_t *found = chosen_admin_pixlite();
    const size_t saved = found ? saved_admin_pixlite(found) : SIZE_MAX;
    const bool same_address = saved != SIZE_MAX && !strcmp(admin_snapshot->controllers[saved].ip, found->ip);
    const bool addable = found && saved == SIZE_MAX && can_add_pixlite(admin_snapshot, found);
    set_button_enabled(admin_pixlites.add, same_address || addable);
    lv_label_set_text_static(lv_obj_get_child(admin_pixlites.add, 0), same_address ? "Scenes & playlists" : "Add PixLite");
    lv_label_set_text_static(admin_pixlites.message, same_address ? "Saved PixLite. Browse its scenes and playlists." :
        saved != SIZE_MAX ? "Saved PixLite. Its Ethernet address has changed." :
        !found ? "Choose a discovered PixLite." :
        addable ? "Tap Add PixLite to save this controller." :
        admin_snapshot->controller_count >= PROFILE_MAX_CONTROLLERS ? "The panel's controller list is full." :
        "This address is in use by a different saved PixLite.");
}

static void show_admin_pixlite_results(void)
{
    if (!admin_pixlites_current()) return;
    wait_for_pointer_release();
    set_button_enabled(admin_pixlites.scan, true);
    if (devices.pending_result != ESP_OK) {
        lv_label_set_text_static(admin_pixlites.message, "Discovery unavailable. Check Ethernet and try again.");
        return;
    }

    char options[PROFILE_MAX_CONTROLLERS * (sizeof(devices.pending.rows[0].model) +
        sizeof(devices.pending.rows[0].ip) + 40) + 64];
    size_t length = (size_t)snprintf(options, sizeof(options), "%s", panel_translate("Choose a discovered PixLite"));
    admin_pixlites.choices.count = 0;
    size_t saved = 0;
    for (size_t index = 0; index < devices.pending.count; ++index) {
        const profile_controller_t *found = &devices.pending.rows[index];
        const bool already_saved = saved_admin_pixlite(found) != SIZE_MAX;
        const int written = snprintf(options + length, sizeof(options) - length, "\n%s (%s)%s%s", found->model, found->ip,
            already_saved ? " - " : "", already_saved ? panel_translate("Saved") : "");
        if (written < 0 || (size_t)written >= sizeof(options) - length) break;
        length += (size_t)written;
        saved += already_saved;
        admin_pixlites.choices.rows[admin_pixlites.choices.count++] = *found;
    }
    ESP_LOGI(TAG, "Native ADAR: %u PixLites discovered, %u saved",
        (unsigned)admin_pixlites.choices.count, (unsigned)saved);
    if (!admin_pixlites.choices.count) {
        clear_admin_pixlite_choices("No PixLites replied. Check Ethernet and scan again.");
        return;
    }
    lv_dropdown_set_options(admin_pixlites.choice, options);
    lv_dropdown_set_selected(admin_pixlites.choice, admin_pixlites.choices.count == 1 ? 1 : 0);
    lv_obj_clear_state(admin_pixlites.choice, LV_STATE_DISABLED);
    choose_admin_pixlite(NULL);
}

static void add_admin_pixlite(lv_event_t *event)
{
    (void)event;
    if (!admin_pixlites_current() || admin.saving || devices.scanning ||
        lv_obj_has_state(admin_pixlites.add, LV_STATE_DISABLED)) return;
    const profile_controller_t *found = chosen_admin_pixlite();
    if (!found) return;
    const size_t saved = saved_admin_pixlite(found);
    if (saved != SIZE_MAX) {
        if (strcmp(admin_snapshot->controllers[saved].ip, found->ip) ||
            cue_ui->profile.revision != admin.revision || !operator_can_act()) return;
        close_admin();
        show_media(saved);
        return;
    }
    if (!can_add_pixlite(admin_snapshot, found)) return;
    admin.activity = lv_tick_get();
    admin.change.controller = *found;
    admin.change.generation = admin.generation;
    admin.change.revision = admin.revision;
    admin.change.kind = ADMIN_ADD_PIXLITE;
    atomic_store(&admin.change.done, false);
    admin.saving = true;
    lv_dropdown_close(admin_pixlites.choice);
    lv_obj_add_state(admin_pixlites.choice, LV_STATE_DISABLED);
    set_button_enabled(admin_pixlites.add, false);
    lv_label_set_text_static(admin_pixlites.message, "Adding PixLite...");
    set_button_enabled(admin_pixlites.scan, false);
    if (xTaskCreate(admin_store, "panel-save", 4096, NULL, 2, NULL) != pdPASS) {
        admin.saving = false;
        set_button_enabled(admin_pixlites.scan, true);
        lv_label_set_text_static(admin_pixlites.message, "Could not start save. Scan again to retry.");
    }
}

static void finish_admin_pixlite_save(void)
{
    if (!admin_pixlites.screen || !admin_session_active() || admin.generation != admin.change.generation) return;
    if (admin.change.result == ESP_OK) {
        panel_profile_snapshot(admin_snapshot);
        admin.revision = admin.change.revision + 1;
        show_admin_pixlite_results();
        for (size_t index = 0; index < admin_pixlites.choices.count; ++index) {
            if (!strcmp(admin_pixlites.choices.rows[index].mac, admin.change.controller.mac)) {
                lv_dropdown_set_selected(admin_pixlites.choice, index + 1);
                choose_admin_pixlite(NULL);
                break;
            }
        }
    } else {
        ESP_LOGW(TAG, "Native PixLite save failed: %s", esp_err_to_name(admin.change.result));
        const char *message = "Profile could not be stored";
        if (admin.change.result == ESP_ERR_INVALID_VERSION) message = "Profile changed. Reopen Admin settings.";
        else if (admin.change.result == ESP_ERR_NOT_SUPPORTED)
            message = "Install compatible recovery firmware before saving new profile features.";
        else if (admin.change.result == ESP_ERR_INVALID_ARG) message = "Invalid panel profile";
        lv_label_set_text(admin_pixlites.message, message);
    }
    set_button_enabled(admin_pixlites.scan, admin_pixlites_current());
}

static void open_admin_pixlites(lv_event_t *event)
{
    (void)event;
    if (!admin_session_active() || admin.saving || devices.scanning) return;
    lv_obj_t *screen = admin_pixlites.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, 480, 480);
    lv_obj_set_style_bg_color(screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text_static(title, "PixLites");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_set_pos(title, 16, 16);
    lv_obj_t *back = menu_button(screen, "Back", 96, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, back_from_admin_pixlites, LV_EVENT_SHORT_CLICKED, NULL);
    admin_pixlites.scan = menu_button(screen, "Scan Ethernet", 448, 48);
    lv_obj_set_pos(admin_pixlites.scan, 16, 74);
    lv_obj_add_event_cb(admin_pixlites.scan, scan_admin_pixlites, LV_EVENT_SHORT_CLICKED, NULL);
    admin_pixlites.choice = lv_dropdown_create(screen);
    lv_obj_set_pos(admin_pixlites.choice, 16, 144);
    lv_obj_set_size(admin_pixlites.choice, 448, 48);
    lv_obj_add_event_cb(admin_pixlites.choice, choose_admin_pixlite, LV_EVENT_VALUE_CHANGED, NULL);
    admin_pixlites.message = lv_label_create(screen);
    lv_obj_set_pos(admin_pixlites.message, 16, 212);
    lv_obj_set_width(admin_pixlites.message, 448);
    lv_obj_set_style_text_font(admin_pixlites.message, panel_font(16), 0);
    admin_pixlites.add = menu_button(screen, "Add PixLite", 216, 48);
    panel_footer_action(admin_pixlites.add, true);
    panel_primary(admin_pixlites.add);
    lv_obj_add_event_cb(admin_pixlites.add, add_admin_pixlite, LV_EVENT_SHORT_CLICKED, NULL);
    clear_admin_pixlite_choices("Scan Ethernet to find PixLites on this network.");
}

static void refresh_devices(lv_event_t *event)
{
    (void)event;
    if (!operator_can_act() || waking || devices.scanning || cue_playback.running || cue_playback.pending) return;
    devices.scanned = true;
    if (!start_device_scan(false)) devices.scan_result = ESP_ERR_NO_MEM;
    render_devices();
}

static void poll_device_scan(void)
{
    if (!devices.scanning || !atomic_load(&devices.done) || cue_ui->swipe.tracking) return;
    devices.scanning = false;
    if (devices.admin_scan) {
        show_admin_pixlite_results();
        return;
    }
    devices.scan_result = devices.pending_result;
    if (devices.scan_result == ESP_OK) devices.found = devices.pending;
    if (lv_obj_is_visible(devices.surface) && !media_is_open()) {
        wait_for_pointer_release();
        render_devices();
    }
}

static void open_devices(lv_event_t *event)
{
    (void)event;
    if (!operator_can_act() || waking || cue_ui->profile.controller_count < 2) return;
    devices.page = 0;
    render_devices();
    lv_obj_clear_flag(devices.surface, LV_OBJ_FLAG_HIDDEN);
    enter_page(devices.surface);
}

static void devices_back(lv_event_t *event)
{
    (void)event;
    close_devices();
}

static void draw_devices(lv_obj_t *screen)
{
    sync_devices_button();

    devices.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(devices.surface);
    lv_obj_set_size(devices.surface, 480, 480);
    lv_obj_set_style_bg_color(devices.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(devices.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(devices.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(devices.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *title = lv_label_create(devices.surface);
    lv_label_set_text_static(title, "Devices");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 20);
    lv_obj_t *back = menu_button(devices.surface, "Back", 96, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, devices_back, LV_EVENT_SHORT_CLICKED, NULL);
    devices.list = lv_obj_create(devices.surface);
    lv_obj_remove_style_all(devices.list);
    lv_obj_set_size(devices.list, 448, 266);
    lv_obj_clear_flag(devices.list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(devices.list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(devices.list, 8, 0);
    lv_obj_align(devices.list, LV_ALIGN_TOP_MID, 0, 70);
    devices.previous = menu_button(devices.surface, "Previous", 122, 44);
    devices.next = menu_button(devices.surface, "Next", 122, 44);
    lv_obj_align(devices.previous, LV_ALIGN_BOTTOM_LEFT, 16, -80);
    lv_obj_align(devices.next, LV_ALIGN_BOTTOM_RIGHT, -16, -80);
    lv_obj_add_event_cb(devices.previous, devices_page, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(devices.next, devices_page, LV_EVENT_SHORT_CLICKED, NULL);
    devices.status = lv_label_create(devices.surface);
    lv_obj_align(devices.status, LV_ALIGN_BOTTOM_MID, 0, -94);
}

static void media_control(lv_event_t *event)
{
    if (!media_user_allowed() || !media_is_open()) return;
    if (media.choosing_binding) admin.activity = lv_tick_get();
    lv_obj_t *button = lv_event_get_target(event);
    if (button == media.scenes || button == media.playlists) {
        const bool playlists = button == media.playlists;
        if (playlists == media.showing_playlists) return;
        media.showing_playlists = playlists;
        media.page = 0;
    } else if (button == media.next && !lv_obj_has_state(button, LV_STATE_DISABLED)) {
        ++media.page;
    } else if (button == media.previous && media.page > 0) {
        --media.page;
    } else return;
    render_media_list(false);
    animate_surface(media.list, surface_opacity, LV_OPA_60, LV_OPA_COVER, CUE_ENTER_MS, NULL);
}

static void select_media_repeat(lv_event_t *event)
{
    if (!media.repeat_sheet) return;
    const uintptr_t choice = (uintptr_t)lv_event_get_user_data(event);
    const bool current = media.choosing_binding || (!media.loading && media.ready && board_ethernet_ch390_link_up() &&
        media_matches_profile() && media.repeat_index < media.catalogue.count &&
        !strcmp(media.repeat_mac, media.controller.mac) &&
        !strcmp(media.repeat_file, media.catalogue.files[media.repeat_index]));
    if (choice && current && media_user_allowed()) {
        if (media.choosing_binding) admin.activity = lv_tick_get();
        set_media_repeat(choice == MEDIA_REPEAT_LOOP);
        if (!media.choosing_binding) media.once[media.repeat_index] = !media.loop;
    }
    close_media_repeat();
    render_media_list(true);
}

static lv_obj_t *media_sheet(lv_obj_t *parent, const char *heading, lv_event_cb_t close)
{
    hide_navigation();
    lv_obj_t *sheet = lv_obj_create(parent);
    lv_obj_remove_style_all(sheet);
    lv_obj_set_size(sheet, 480, 480);
    lv_obj_set_style_bg_color(sheet, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_clear_flag(sheet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(sheet);
    lv_label_set_text_static(title, heading);
    lv_obj_set_width(title, 280);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *back = menu_button(sheet, "Back", 96, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, close, LV_EVENT_SHORT_CLICKED, NULL);
    return sheet;
}

static void media_header_refresh(lv_obj_t *sheet, lv_event_cb_t read)
{
    lv_obj_t *refresh = panel_button(sheet, 44, 44);
    lv_obj_align(refresh, LV_ALIGN_TOP_RIGHT, -124, 4);
    lv_obj_set_style_bg_opa(refresh, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(refresh, 0, 0);
    lv_obj_center(panel_image(refresh, &art_replay, PANEL_MUTED));
    lv_obj_add_event_cb(refresh, read, LV_EVENT_SHORT_CLICKED, NULL);
}

static void open_media_repeat(lv_event_t *event)
{
    (void)event;
    if (!media_is_open() || media.output_sheet || media.repeat_sheet || !media_user_allowed()) return;
    if (media.choosing_binding) admin.activity = lv_tick_get();
    lv_obj_t *sheet = media_sheet(media.surface, "Repeat", select_media_repeat);
    media.repeat_sheet = sheet;
    if (!media.choosing_binding) {
        lv_obj_t *caption = lv_label_create(sheet);
        char name[PIXLITE_MEDIA_NAME_BYTES]; strcpy(name, media.repeat_file);
        char *extension = strrchr(name, '.'); if (extension) *extension = 0;
        panel_caption(caption, name, 448);
        lv_obj_set_pos(caption, 16, 72);
    }
    lv_obj_t *once = menu_button(sheet, "Play once", 448, 56);
    lv_obj_align(once, LV_ALIGN_TOP_MID, 0, 120);
    lv_obj_add_event_cb(once, select_media_repeat, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)MEDIA_REPEAT_ONCE);
    lv_obj_t *loop = menu_button(sheet, "Loop", 448, 56);
    lv_obj_align(loop, LV_ALIGN_TOP_MID, 0, 188);
    lv_obj_add_event_cb(loop, select_media_repeat, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)MEDIA_REPEAT_LOOP);
    lv_obj_add_state(media.loop ? loop : once, LV_STATE_CHECKED);
}

static void play_selected_media(lv_event_t *event)
{
    if (event && !media.choosing_binding) return;
    if (!media_is_open() || media.output_sheet || media.repeat_sheet || media.loading || !media.ready ||
        !board_ethernet_ch390_link_up() || !media_matches_profile() || !media_user_allowed() ||
        media.selected >= media.catalogue.count) return;
    profile_cue_playback_t binding = {.mode = media.loop ? PROFILE_CUE_FILE_LOOP : PROFILE_CUE_FILE_ONCE};
    strcpy(binding.mac, media.controller.mac);
    strcpy(binding.file, media.catalogue.files[media.selected]);
    if (media.choosing_binding) {
        admin.binding_draft = binding;
        admin.colour_draft = (profile_cue_colour_t){0};
        close_media();
        sync_binding_caption();
        lv_event_send(admin.choose_binding, LV_EVENT_VALUE_CHANGED, NULL);
        return;
    }
    offer_file_playback(media.showing_playlists ? "Playlist" : "Scene", &binding);
}

static void media_row_action(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *input = lv_indev_get_act();
    if (code == LV_EVENT_PRESSED) {
        media.row_armed = input != NULL;
        media.row_pressed = button;
        if (input) lv_indev_get_point(input, &media.row_origin);
    } else if (code == LV_EVENT_PRESSING && input) {
        lv_point_t point; lv_indev_get_point(input, &point);
        if (abs(point.x - media.row_origin.x) > 10 || abs(point.y - media.row_origin.y) > 10) media.row_armed = false;
    } else if (code == LV_EVENT_PRESS_LOST) media.row_armed = false;
    else if (code == LV_EVENT_SHORT_CLICKED) {
        const bool armed = media.row_armed && media.row_pressed == button;
        media.row_armed = false;
        const size_t index = (uintptr_t)lv_event_get_user_data(event) / 2;
        if (!armed || media.choosing_binding || !media_is_open() || media.output_sheet || media.repeat_sheet ||
            media.loading || !media.ready || !board_ethernet_ch390_link_up() || !media_matches_profile() ||
            !media_user_allowed() || index >= media.catalogue.count) return;
        select_media(event);
        if ((uintptr_t)lv_event_get_user_data(event) % 2) play_selected_media(NULL);
        else {
            media.repeat_index = index;
            strcpy(media.repeat_file, media.catalogue.files[index]);
            strcpy(media.repeat_mac, media.controller.mac);
            open_media_repeat(NULL);
        }
    }
}

static void return_to_live(lv_event_t *event)
{
    (void)event;
    if (!media.output_sheet || media.diagnostics || media.intensity.sheet || media.power.sheet || media.loading || !media.last_mode ||
        strcmp(media.last_mode, "playback") != 0 || !media_matches_profile()) return;
    offer_controller_action("Return to Live", &media.controller, PIXLITE_ACTION_LIVE, NULL, NULL, NULL);
}

static void blank_media(lv_event_t *event)
{
    (void)event;
    if (!media.output_sheet || media.diagnostics || media.intensity.sheet || media.power.sheet ||
        media.loading || !can_blank_media() || !media_matches_profile()) return;
    offer_controller_action("Blank output", &media.controller, PIXLITE_ACTION_BLANK, NULL, NULL, NULL);
}

static void open_media_diagnostics(lv_event_t *event)
{
    (void)event;
    const size_t target = lv_dropdown_get_selected(media.target);
    if (!media.output_sheet || media.diagnostics || media.intensity.sheet || media.power.sheet || !media_user_allowed() ||
        target >= cue_ui->profile.controller_count || cue_ui->profile.revision != panel_profile_revision()) return;
    lv_obj_t *sheet = media_sheet(media.output_sheet, "Diagnostics", close_media_diagnostics);
    media.diagnostics = sheet;
    lv_obj_t *saved = lv_label_create(sheet);
    lv_label_set_text_fmt(saved, "Saved controller  %s", cue_ui->profile.controllers[target].ip);
    lv_obj_align(saved, LV_ALIGN_TOP_LEFT, 16, 68);
    media.diagnostic_text = lv_label_create(sheet);
    lv_obj_set_width(media.diagnostic_text, 448);
    lv_obj_set_style_text_font(media.diagnostic_text, panel_font(14), 0);
    lv_obj_align(media.diagnostic_text, LV_ALIGN_TOP_LEFT, 16, 102);
    lv_label_set_text_static(media.diagnostic_text, "Refresh to read controller diagnostics.");
    lv_obj_t *refresh = menu_button(sheet, "Refresh", 218, 48);
    lv_obj_align(refresh, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_add_event_cb(refresh, read_media_diagnostics, LV_EVENT_SHORT_CLICKED, NULL);
}

static void stage_intensity(lv_event_t *event)
{
    if (!media.intensity.valid) return;
    if (lv_event_get_target(event) == media.intensity.output) update_intensity_selection();
    else lv_label_set_text_fmt(media.intensity.requested, "Requested %u%%", (unsigned)lv_slider_get_value(media.intensity.slider));
}

static void confirm_intensity(lv_event_t *event)
{
    if (!media.intensity.sheet || !media.intensity.valid ||
        !panel_readback_fresh(media.intensity.sampled_at, esp_timer_get_time()) || media.loading ||
        !media_user_allowed() || !media_matches_profile()) return;
    const unsigned selected = lv_dropdown_get_selected(media.intensity.output);
    if (selected >= media.intensity.count) return;
    const bool release = lv_event_get_target(event) == media.intensity.release;
    const intensity_selection_t selection = {.output = media.intensity.outputs[selected],
        .percent = release ? 0 : (unsigned)lv_slider_get_value(media.intensity.slider)};
    if (release && !media.intensity.snapshot.outputs[selection.output].high_priority) return;
    offer_controller_action(release ? "Release override" : "Apply intensity", &media.controller,
        release ? PIXLITE_ACTION_INTENSITY_RELEASE : PIXLITE_ACTION_INTENSITY_SET, NULL, &selection, NULL);
}

static void open_media_intensity(lv_event_t *event)
{
    (void)event;
    const size_t target = lv_dropdown_get_selected(media.target);
    if (!media.output_sheet || media.diagnostics || media.intensity.sheet || media.power.sheet || !media_user_allowed() ||
        target >= cue_ui->profile.controller_count || cue_ui->profile.revision != panel_profile_revision()) return;
    lv_obj_t *sheet = media_sheet(media.output_sheet, "Intensity", close_media_intensity);
    media.intensity.sheet = sheet;
    lv_obj_t *caption = lv_label_create(sheet);
    panel_caption(caption, display_controller(&cue_ui->profile.controllers[target]), 448);
    lv_obj_align(caption, LV_ALIGN_TOP_LEFT, 16, 76);
    media_header_refresh(sheet, read_media_intensity);
    lv_obj_t *output_label = lv_label_create(sheet);
    lv_label_set_text_static(output_label, "Output");
    lv_obj_align(output_label, LV_ALIGN_TOP_LEFT, 16, 135);
    media.intensity.output = lv_dropdown_create(sheet);
    lv_dropdown_set_options_static(media.intensity.output, "Unavailable");
    lv_obj_set_size(media.intensity.output, 448, 44);
    lv_obj_align(media.intensity.output, LV_ALIGN_TOP_MID, 0, 155);
    lv_obj_add_event_cb(media.intensity.output, stage_intensity, LV_EVENT_VALUE_CHANGED, NULL);
    media.intensity.readback = lv_label_create(sheet);
    lv_obj_align(media.intensity.readback, LV_ALIGN_TOP_LEFT, 16, 211);
    media.intensity.requested = lv_label_create(sheet);
    lv_obj_align(media.intensity.requested, LV_ALIGN_TOP_LEFT, 16, 262);
    media.intensity.slider = lv_slider_create(sheet);
    lv_slider_set_range(media.intensity.slider, 0, 100);
    lv_obj_set_style_bg_color(media.intensity.slider, lv_color_hex(0xd5d5d7), LV_PART_KNOB);
    lv_obj_set_size(media.intensity.slider, 416, 28);
    lv_obj_set_ext_click_area(media.intensity.slider, 10);
    lv_obj_align(media.intensity.slider, LV_ALIGN_TOP_MID, 0, 295);
    lv_obj_add_event_cb(media.intensity.slider, stage_intensity, LV_EVENT_VALUE_CHANGED, NULL);
    media.intensity.message = lv_label_create(sheet);
    lv_obj_set_width(media.intensity.message, 448);
    lv_obj_align(media.intensity.message, LV_ALIGN_TOP_LEFT, 16, 344);
    lv_label_set_text_static(media.intensity.message, "Refresh to read the selected controller.");
    media.intensity.apply = menu_button(sheet, "Apply intensity", 218, 48);
    lv_obj_align(media.intensity.apply, LV_ALIGN_BOTTOM_RIGHT, -16, -16);
    panel_primary(media.intensity.apply);
    lv_obj_add_event_cb(media.intensity.apply, confirm_intensity, LV_EVENT_SHORT_CLICKED, NULL);
    media.intensity.release = menu_button(sheet, "Release override", 218, 48);
    lv_obj_align(media.intensity.release, LV_ALIGN_BOTTOM_LEFT, 16, -16);
    lv_obj_add_event_cb(media.intensity.release, confirm_intensity, LV_EVENT_SHORT_CLICKED, NULL);
    invalidate_media_intensity();
}

static void refresh_media_power(lv_event_t *event)
{
    (void)event;
    start_media_read(MEDIA_READ_POWER);
}

static void page_media_power(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    if (!media.power.valid || !board_ethernet_ch390_link_up() || !media_power_fresh() ||
        !media_matches_profile() || !media_user_allowed() || lv_obj_has_state(button, LV_STATE_DISABLED)) return;
    if (button == media.power.next) ++media.power.page;
    else --media.power.page;
    render_media_power();
}

static void open_media_power(lv_event_t *event)
{
    (void)event;
    if (!media.output_sheet || media.diagnostics || media.intensity.sheet || media.power.sheet ||
        !media.power_capable || !cue_ui->profile.power_page_enabled ||
        !media_user_allowed() || !media_matches_profile()) return;
    lv_obj_t *sheet = media_sheet(media.output_sheet, "Power & fuses", close_media_power);
    media.power.sheet = sheet;
    media.power.readings = lv_obj_create(sheet);
    lv_obj_remove_style_all(media.power.readings);
    lv_obj_set_size(media.power.readings, 448, 316);
    lv_obj_align(media.power.readings, LV_ALIGN_TOP_LEFT, 16, 72);
    lv_obj_clear_flag(media.power.readings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(media.power.readings, draw_power_bars, LV_EVENT_DRAW_MAIN, NULL);
    media.power.message = lv_label_create(sheet);
    lv_obj_set_width(media.power.message, 448);
    lv_obj_set_style_text_font(media.power.message, panel_font(14), 0);
    lv_obj_set_style_text_align(media.power.message, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(media.power.message, LV_ALIGN_BOTTOM_MID, 0, -70);
    lv_label_set_text_static(media.power.message, "Refresh to read controller power and fuse status.");
    media.power.previous = menu_button(sheet, "Previous", 132, 48);
    media.power.next = menu_button(sheet, "Next", 132, 48);
    lv_obj_align(media.power.previous, LV_ALIGN_BOTTOM_LEFT, 16, -16);
    lv_obj_align(media.power.next, LV_ALIGN_BOTTOM_RIGHT, -16, -16);
    lv_obj_add_event_cb(media.power.previous, page_media_power, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(media.power.next, page_media_power, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *refresh = menu_button(sheet, "Refresh", 132, 48);
    lv_obj_align(refresh, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_add_event_cb(refresh, refresh_media_power, LV_EVENT_SHORT_CLICKED, NULL);
    clear_media_power();
}

static void open_media_output(lv_event_t *event)
{
    (void)event;
    const size_t target = lv_dropdown_get_selected(media.target);
    if (!media_is_open() || media.choosing_binding || media.repeat_sheet || media.output_sheet ||
        !media_user_allowed() || cue_ui->profile.revision != panel_profile_revision() ||
        target >= cue_ui->profile.controller_count) return;
    lv_obj_t *sheet = media_sheet(media.surface, "Output controls", close_media_output);
    media.output_sheet = sheet;
    lv_anim_del(media.list, surface_opacity);
    lv_obj_clean(media.list);
    const profile_controller_t *controller = &cue_ui->profile.controllers[target];
    lv_obj_t *caption = lv_label_create(sheet);
    panel_caption(caption, display_controller(controller), 448);
    lv_obj_align(caption, LV_ALIGN_TOP_LEFT, 16, 84);
    media.mode = lv_label_create(sheet);
    lv_obj_align(media.mode, LV_ALIGN_TOP_LEFT, 16, 144);
    media.blank = menu_button(sheet, "Blank", 218, 56);
    lv_obj_align(media.blank, LV_ALIGN_TOP_LEFT, 16, 204);
    lv_obj_add_event_cb(media.blank, blank_media, LV_EVENT_SHORT_CLICKED, NULL);
    media.live = menu_button(sheet, "Return to Live", 218, 56);
    lv_obj_align(media.live, LV_ALIGN_TOP_RIGHT, -16, 204);
    lv_obj_add_event_cb(media.live, return_to_live, LV_EVENT_SHORT_CLICKED, NULL);
    media.output_status = lv_label_create(sheet);
    lv_obj_set_width(media.output_status, 448);
    lv_obj_align(media.output_status, LV_ALIGN_TOP_LEFT, 16, 288);
    lv_label_set_text_static(media.output_status, "");
    lv_obj_t *intensity = menu_button(sheet, "Intensity", 218, 48);
    lv_obj_align(intensity, LV_ALIGN_TOP_LEFT, 16, 349);
    lv_obj_add_event_cb(intensity, open_media_intensity, LV_EVENT_SHORT_CLICKED, NULL);
    media.power_button = menu_button(sheet, "Power & fuses", 218, 48);
    lv_obj_align(media.power_button, LV_ALIGN_TOP_RIGHT, -16, 349);
    lv_obj_add_event_cb(media.power_button, open_media_power, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *refresh = menu_button(sheet, "Refresh", 218, 48);
    lv_obj_align(refresh, LV_ALIGN_BOTTOM_LEFT, 16, -16);
    lv_obj_add_event_cb(refresh, read_output_mode, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *diagnostics = menu_button(sheet, "Diagnostics", 218, 48);
    lv_obj_align(diagnostics, LV_ALIGN_BOTTOM_RIGHT, -16, -16);
    lv_obj_add_event_cb(diagnostics, open_media_diagnostics, LV_EVENT_SHORT_CLICKED, NULL);
    update_output_controls();
}

static void media_back(lv_event_t *event)
{
    (void)event;
    if (media.choosing_binding && media_user_allowed()) admin.activity = lv_tick_get();
    close_media();
}

static uint64_t network_now(void *context)
{
    (void)context;
    return (uint64_t)esp_timer_get_time() / 1000;
}

static void touch_network_session(void)
{
    admin.activity = lv_tick_get();
    atomic_store(&network.activity_ms, (uint32_t)network_now(NULL));
}

static bool network_authorized(void *context, unsigned generation)
{
    (void)context;
    return generation && generation == atomic_load(&network.generation) &&
        (!network.adar_owned || adar_control_authorized(network.adar_ticket)) &&
        (uint32_t)((uint32_t)network_now(NULL) - atomic_load(&network.activity_ms)) < ADMIN_IDLE_MS &&
        generation == profile_auth_generation();
}

static bool network_eligible(void *context, const panel_network_settings_t *settings)
{
    (void)context;
    (void)settings;
    return panel_profile_revision() == network.revision;
}

static bool network_apply(void *context, const panel_network_settings_t *settings)
{
    (void)context;
    return panel_network_eth_apply(settings);
}

static bool network_matches(void *context, const panel_network_settings_t *settings)
{
    (void)context;
    return panel_network_eth_matches(settings);
}

typedef struct {
    const panel_network_settings_t *settings;
    uint64_t started;
    unsigned generation;
    panel_network_save_t result;
} network_commit_t;

static esp_err_t network_commit(void *context)
{
    network_commit_t *commit = context;
    const uint64_t now = network_now(NULL);
    if (!network_authorized(NULL, commit->generation) || !network_eligible(NULL, commit->settings) ||
        now < commit->started || now - commit->started >= PANEL_NETWORK_TRIAL_MS) return ESP_ERR_INVALID_STATE;
    commit->result = panel_network_store(&network.state.confirmed, commit->settings);
    return ESP_OK;
}

static panel_network_save_t network_save(void *context, unsigned generation, uint64_t started,
                                        const panel_network_settings_t *settings)
{
    (void)context;
    network_commit_t commit = {.settings = settings, .started = started, .generation = generation,
                               .result = PANEL_NETWORK_SAVE_REFUSED};
    profile_auth_apply(generation, network_commit, &commit);
    return commit.result;
}

static const panel_network_ops_t network_ops = {
    .now_ms = network_now, .authorized = network_authorized, .eligible = network_eligible,
    .apply = network_apply, .matches = network_matches, .save = network_save,
};

static void publish_network_phase(void)
{
    panel_ethernet_report_t phase = PANEL_ETHERNET_IDLE;
    switch (network.state.phase) {
    case PANEL_NETWORK_TRIAL: phase = PANEL_ETHERNET_TRIAL; break;
    case PANEL_NETWORK_RESTORING:
    case PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING: phase = PANEL_ETHERNET_CHANGING; break;
    case PANEL_NETWORK_RESTORE_REQUIRED: phase = PANEL_ETHERNET_RESTORE_REQUIRED; break;
    case PANEL_NETWORK_STORAGE_UNKNOWN:
    case PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED: phase = PANEL_ETHERNET_STORAGE_UNKNOWN; break;
    default: break;
    }
    panel_ethernet_publish(phase);
}

static void start_network(void)
{
    if (panel_network_load(&network.state.confirmed) != ESP_OK) {
        panel_ethernet_publish(PANEL_ETHERNET_STORAGE_UNKNOWN);
        ESP_LOGE(TAG, "Saved Ethernet settings could not be read");
        return;
    }
    if (!network.state.confirmed.automatic && !panel_network_eth_apply(&network.state.confirmed)) {
        const panel_network_settings_t automatic = {.automatic = true};
        if (!panel_network_eth_apply(&automatic)) ESP_LOGE(TAG, "Automatic Ethernet restore failed");
        panel_ethernet_publish(PANEL_ETHERNET_RESTORE_REQUIRED);
        ESP_LOGE(TAG, "Saved Ethernet settings could not be applied");
        return;
    }
    network.available = true;
    panel_network_web_start();
}

static void network_worker(void *context)
{
    (void)context;
    if (network.action == NETWORK_APPLY) {
        network.succeeded = panel_network_begin(&network.state, &network.candidate,
                                                atomic_load(&network.generation), &network_ops);
    } else if (network.action == NETWORK_KEEP) {
        network.succeeded = panel_network_keep(&network.state, &network_ops);
    } else if (network.action == NETWORK_RECONCILE) {
        panel_network_poll(&network.state, &network_ops);
        network.succeeded = network.state.phase == PANEL_NETWORK_READY;
    } else if (network.action == NETWORK_ADAR_CHECK) {
        network.succeeded = network_authorized(NULL, network.state.generation) &&
            network_matches(NULL, &network.state.trial);
    } else {
        network.succeeded = panel_network_restore(&network.state, &network_ops);
    }
    atomic_store(&network.done, true);
    vTaskDelete(NULL);
}

static bool queue_network(unsigned action)
{
    if (network.running) return false;
    network.action = action;
    network.running = true;
    atomic_store(&network.done, false);
    panel_ethernet_publish(PANEL_ETHERNET_CHANGING);
    if (xTaskCreate(network_worker, "panel-network", 4096, NULL, 2, NULL) == pdPASS) return true;
    network.running = false;
    publish_network_phase();
    return false;
}

static void report_web_network(void)
{
    if (!network.web_owned) return;
    panel_network_web_phase_t phase = PANEL_WEB_CHANGING;
    bool terminal = false;
    if (!network.running) {
        if (network.state.phase == PANEL_NETWORK_TRIAL) phase = PANEL_WEB_TRIAL;
        else if (network.state.phase == PANEL_NETWORK_READY) {
            phase = network.action == NETWORK_KEEP && network.succeeded ? PANEL_WEB_KEPT :
                network.action == NETWORK_APPLY ? PANEL_WEB_REFUSED : PANEL_WEB_RESTORED;
            terminal = true;
        } else if (network.state.phase != PANEL_NETWORK_RESTORING &&
                   network.state.phase != PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING) phase = PANEL_WEB_RECOVERY;
    }
    if (panel_network_web_publish(network.web_token, phase, network.state.started_ms) && terminal) {
        network.web_owned = false;
        const unsigned local = admin.generation == profile_auth_generation() &&
            lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS ? admin.generation : 0;
        atomic_store(&network.generation, local);
    }
}

static void take_web_network(void)
{
    panel_network_web_command_t command;
    if (!panel_network_web_take(network_now(NULL), &command)) return;
    if (command.operation != PANEL_WEB_APPLY) {
        if (!network.web_owned || network.running || strcmp(command.token, network.web_token) ||
            command.generation != atomic_load(&network.generation) || command.revision != network.revision) return;
        if (command.operation == PANEL_WEB_KEEP && network.state.phase != PANEL_NETWORK_TRIAL) return;
        queue_network(command.operation == PANEL_WEB_KEEP ? NETWORK_KEEP : NETWORK_RESTORE);
        report_web_network();
        return;
    }
    bool reserved = false;
    if (network.running || network.leased || network.web_owned || network.adar_owned || network.adar_waiting || network.state.phase != PANEL_NETWORK_READY ||
        admin.generation || admin.verifying || !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) ||
        admin.saving || media.loading || cue_playback.pending || cue_playback.running ||
        command.generation != profile_auth_generation() || !(reserved = panel_network_reserve())) goto refused;
    panel_profile_snapshot(admin_snapshot);
    if (admin_snapshot->revision != command.revision || panel_profile_revision() != command.revision) goto refused;
    for (size_t i = 0; !command.settings.automatic && i < admin_snapshot->controller_count; ++i) {
        uint32_t address;
        if (panel_network_parse_ipv4(admin_snapshot->controllers[i].ip, &address) && address == command.settings.address) goto refused;
    }
    network.revision = command.revision;
    network.candidate = command.settings;
    network.address_conflict = network.address_failed = false;
    network.web_owned = network.leased = true;
    strcpy(network.web_token, command.token);
    atomic_store(&network.generation, command.generation);
    atomic_store(&network.activity_ms, (uint32_t)network_now(NULL));
    if (queue_network(NETWORK_APPLY)) {
        report_web_network();
        return;
    }
    network.web_owned = network.leased = false;
refused:
    if (reserved) panel_network_release();
    panel_network_web_publish(command.token, PANEL_WEB_REFUSED, 0);
}

static void report_adar_network(void)
{
    if (!network.adar_owned || network.running) return;
    if (network.state.phase == PANEL_NETWORK_READY || network.state.phase == PANEL_NETWORK_STORAGE_UNKNOWN) {
        const uint16_t result = network.state.phase == PANEL_NETWORK_READY &&
            network.action == NETWORK_KEEP && network.succeeded ? 0 : 2;
        if (adar_control_finish(network.adar_ticket, result) && adar_control_release(network.adar_ticket)) {
            network.adar_owned = false;
            atomic_store(&network.generation, 0);
        }
        return;
    }
    if (network.state.phase == PANEL_NETWORK_RESTORE_REQUIRED ||
        network.state.phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED) {
        adar_control_finish(network.adar_ticket, 2);
        return; /* The existing recovery hold and lease remain. */
    }
    if (network.state.phase != PANEL_NETWORK_TRIAL || network.adar_decided) return;
    if (network.action == NETWORK_ADAR_CHECK && network.succeeded) {
        network.adar_decided = true;
        queue_network(NETWORK_KEEP); /* One attempt; the worker revalidates. */
    } else if (network_now(NULL) - network.reconciled_ms >= 500) {
        network.reconciled_ms = network_now(NULL);
        queue_network(NETWORK_ADAR_CHECK);
    }
}

static void take_adar_network(void)
{
    if (!network.adar_waiting) {
        if (!adar_control_take(network_now(NULL), &network.adar_wait)) return;
        network.adar_waiting = true;
        pixlite_pause_background();
    }
    adar_command_t command = network.adar_wait;
    bool reserved = false;
    const uint64_t now = network_now(NULL);
    if (now < command.offered_ms || now - command.offered_ms >= 5000 || !adar_control_authorized(command.ticket) || network.running || network.leased ||
        network.web_owned || network.adar_owned || network.state.phase != PANEL_NETWORK_READY ||
        admin.generation || admin.verifying || !lv_obj_has_flag(admin.surface, LV_OBJ_FLAG_HIDDEN) ||
        admin.saving || media.loading || cue_playback.pending || cue_playback.running) goto refused;
    if (pixlite_background_active()) return; /* Cooperatively stop reads within the original offer window. */
    if (!(reserved = panel_network_reserve())) goto refused;
    panel_profile_snapshot(admin_snapshot);
    if (admin_snapshot->revision != command.revision) goto refused;
    for (size_t i = 0; !command.settings.automatic && i < admin_snapshot->controller_count; ++i) {
        uint32_t address;
        if (panel_network_parse_ipv4(admin_snapshot->controllers[i].ip, &address) && address == command.settings.address) goto refused;
    }
    if (!command.settings.automatic) command.settings.dns = network.state.confirmed.dns;
    network.revision = command.revision;
    network.candidate = command.settings;
    network.adar_ticket = command.ticket;
    network.adar_owned = network.leased = true;
    network.adar_waiting = false;
    network.adar_decided = false;
    network.address_conflict = network.address_failed = false;
    atomic_store(&network.generation, command.generation);
    atomic_store(&network.activity_ms, (uint32_t)network_now(NULL));
    if (queue_network(NETWORK_APPLY)) return;
    network.adar_owned = network.leased = false;
refused:
    network.adar_waiting = false;
    if (reserved) panel_network_release();
    adar_control_finish(command.ticket, 2);
    adar_control_release(command.ticket);
}

static void set_network_controls(void)
{
    const bool editing = !network.web_owned && !network.adar_owned && !network.running && network.state.phase == PANEL_NETWORK_READY;
    const bool fixed = lv_dropdown_get_selected(network.mode) == 1;
    set_button_enabled(network.mode, editing);
    for (size_t i = 0; i < 4; ++i) set_button_enabled(network.fields[i], editing && fixed);
    set_button_enabled(network.apply, editing);
    if (network.adar_button) {
        set_button_enabled(network.adar_button, editing && adar_control_supported());
        if (network.leased) lv_obj_add_flag(network.adar_button, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(network.adar_button, LV_OBJ_FLAG_HIDDEN);
    }
    if (network.services_button) {
        set_button_enabled(network.services_button, editing && panel_services_available());
        if (network.leased) lv_obj_add_flag(network.services_button, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(network.services_button, LV_OBJ_FLAG_HIDDEN);
    }
    set_button_enabled(network.keep, !network.web_owned && !network.adar_owned && !network.running && network.state.phase == PANEL_NETWORK_TRIAL);
    set_button_enabled(network.rollback, !network.running && network.leased);
    if (network.leased) {
        lv_obj_add_flag(network.apply, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(network.keep, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(network.rollback, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(network.apply, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(network.keep, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(network.rollback, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ipv4_text(char out[16], uint32_t value)
{
    snprintf(out, 16, "%u.%u.%u.%u", (unsigned)(value >> 24), (unsigned)(value >> 16 & 255),
             (unsigned)(value >> 8 & 255), (unsigned)(value & 255));
}

static void sync_network_draft(void)
{
    const panel_network_settings_t *confirmed = &network.state.confirmed;
    lv_dropdown_set_selected(network.mode, confirmed->automatic ? 0 : 1);
    panel_network_settings_t draft = *confirmed;
    if (confirmed->automatic) {
        draft = (panel_network_settings_t){0};
        panel_network_eth_read(&draft);
    }
    const uint32_t values[] = {draft.address, draft.mask, draft.gateway, draft.dns};
    for (size_t i = 0; i < 4; ++i) {
        network.draft[i][0] = '\0';
        if (values[i]) ipv4_text(network.draft[i], values[i]);
    }
    for (size_t i = 0; i < 4; ++i) {
        lv_label_set_text(lv_obj_get_child(network.fields[i], 0), network.draft[i][0] ? network.draft[i] : "None");
    }
}

static void poll_network(void)
{
    if (!network.available) return;
    report_web_network();
    take_web_network();
    report_adar_network();
    take_adar_network();
    if (network.running && atomic_load(&network.done)) {
        network.running = false;
        publish_network_phase();
        const panel_network_phase_t phase = network.state.phase;
        if (phase == PANEL_NETWORK_READY || phase == PANEL_NETWORK_STORAGE_UNKNOWN) {
            if (network.leased) panel_network_release();
            network.leased = false;
        }
        if (network.screen) {
            if (phase == PANEL_NETWORK_READY && network.succeeded) sync_network_draft();
            const char *message = phase == PANEL_NETWORK_STORAGE_UNKNOWN ? "Saved settings require recovery" :
                phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED || phase == PANEL_NETWORK_RESTORE_REQUIRED
                ? "Restore failed. Choose Roll back to try again." :
                phase == PANEL_NETWORK_RESTORING || phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING ?
                "Restoring confirmed Ethernet settings..." :
                network.address_conflict ? "Address in use. Confirmed settings restored." :
                network.address_failed ? "Address check failed. Confirmed settings restored." :
                phase == PANEL_NETWORK_TRIAL ? "Check the wired connection before keeping settings" :
                !network.succeeded ? "Change refused. Confirmed settings restored." :
                network.action == NETWORK_KEEP ? "Ethernet settings kept" : "Confirmed Ethernet settings restored";
            lv_label_set_text_static(network.message, message);
            set_network_controls();
        }
    }
    report_web_network();
    report_adar_network();
    if (network.running || (network.state.phase == PANEL_NETWORK_READY && network.state.confirmed.automatic)) return;
    const panel_network_acd_state_t acd = panel_network_eth_acd_state();
    const bool static_fault = acd == PANEL_NETWORK_ACD_CONFLICT || acd == PANEL_NETWORK_ACD_FAILED;
    if (network.state.phase == PANEL_NETWORK_RESTORING ||
        network.state.phase == PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING) {
        if (static_fault) {
            network.state.phase = network.state.phase == PANEL_NETWORK_RESTORING ?
                PANEL_NETWORK_RESTORE_REQUIRED : PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED;
            publish_network_phase();
            if (network.screen) {
                lv_label_set_text_static(network.message, "Restore failed. Choose Roll back to try again.");
                set_network_controls();
            }
        } else if (network_now(NULL) - network.reconciled_ms >= 500) {
            network.reconciled_ms = network_now(NULL);
            queue_network(NETWORK_RECONCILE);
        }
        return;
    }
    if (network.state.phase == PANEL_NETWORK_READY && !network.state.confirmed.automatic && static_fault) {
        if (panel_ethernet_observe().phase != PANEL_ETHERNET_RESTORE_REQUIRED)
            panel_ethernet_publish(PANEL_ETHERNET_RESTORE_REQUIRED);
        if (network.screen) lv_label_set_text_static(network.message, acd == PANEL_NETWORK_ACD_CONFLICT ?
            "Address in use. Choose a different address." : "Address check failed. Edit Network settings.");
    }
    if (network.state.phase != PANEL_NETWORK_TRIAL) return;
    if (!network.state.trial.automatic && static_fault) {
        network.address_conflict = acd == PANEL_NETWORK_ACD_CONFLICT;
        network.address_failed = !network.address_conflict;
        if (queue_network(NETWORK_RESTORE) && network.screen) set_network_controls();
        return;
    }
    const uint64_t now = network_now(NULL);
    const uint64_t started = network.state.started_ms;
    if (!network_authorized(NULL, network.state.generation) || !network_eligible(NULL, &network.state.trial) ||
        now < started || now - started >= PANEL_NETWORK_TRIAL_MS) {
        if (queue_network(NETWORK_RESTORE) && network.screen) set_network_controls();
        return;
    }
    if (network.screen) {
        char text[84];
        const unsigned remaining = (unsigned)((PANEL_NETWORK_TRIAL_MS - (now - started) + 999) / 1000);
        snprintf(text, sizeof(text), network.adar_owned ? "%u s left. Assistant IP change is being verified." :
            network.web_owned ? "%u s left. Confirm this trial in the web interface." :
            acd == PANEL_NETWORK_ACD_PROBING ?
            "%u s left. Checking the address on Ethernet." :
            acd == PANEL_NETWORK_ACD_WAIT_LINK ? "%u s left. Connect Ethernet to check this address." :
            "%u s left. Check the wired connection before keeping settings.", remaining);
        if (strcmp(lv_label_get_text(network.message), text) != 0) lv_label_set_text(network.message, text);
    }
}

static void close_network(void)
{
    panel_services_ui_close();
    close_adar_ui();
    if (!network.web_owned && !network.adar_owned) atomic_store(&network.generation, 0);
    if (network.screen) {
        wait_for_pointer_release();
        lv_dropdown_close(network.mode);
        lv_obj_del(network.screen);
        network.screen = NULL;
        network.keypad = NULL;
    }
}

static void network_back(lv_event_t *event)
{
    (void)event;
    close_network();
    show_admin_menu();
}

static void network_action(lv_event_t *event)
{
    if (network.screen == NULL || network.running || network.keypad) return;
    lv_obj_t *target = lv_event_get_target(event);
    if (target == network.rollback && network.leased) {
        if (queue_network(NETWORK_RESTORE)) set_network_controls();
        return;
    }
    if (!network_authorized(NULL, admin.generation) || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
    touch_network_session();
    if (target == network.mode) {
        set_network_controls();
        return;
    }
    if (target == network.keep) {
        if (network.web_owned || network.adar_owned) return;
        if (network.state.phase == PANEL_NETWORK_TRIAL && queue_network(NETWORK_KEEP)) set_network_controls();
        return;
    }
    if (target != network.apply || network.state.phase != PANEL_NETWORK_READY || network.leased || network.web_owned || network.adar_owned) return;
    panel_network_settings_t next = {.automatic = lv_dropdown_get_selected(network.mode) == 0};
    if (!next.automatic) {
        if (!panel_network_parse_ipv4(network.draft[0], &next.address) ||
            !panel_network_parse_ipv4(network.draft[1], &next.mask) ||
            (network.draft[2][0] && !panel_network_parse_ipv4(network.draft[2], &next.gateway)) ||
            (network.draft[3][0] && !panel_network_parse_ipv4(network.draft[3], &next.dns))) {
            lv_label_set_text_static(network.message, "Check the IPv4 address, mask, gateway and DNS.");
            return;
        }
    }
    if (!panel_network_valid(&next)) {
        lv_label_set_text_static(network.message, "Check the IPv4 address, mask, gateway and DNS.");
        return;
    }
    if (admin.saving || cue_playback.pending || cue_playback.running || media.loading || !panel_network_reserve()) {
        lv_label_set_text_static(network.message, "Wait for the current operation to finish.");
        return;
    }
    network.revision = panel_profile_revision();
    if (network.revision != admin_snapshot->revision) {
        panel_network_release();
        lv_label_set_text_static(network.message, "Profile changed. Reopen Admin settings.");
        return;
    }
    for (size_t i = 0; !next.automatic && i < admin_snapshot->controller_count; ++i) {
        uint32_t address;
        if (panel_network_parse_ipv4(admin_snapshot->controllers[i].ip, &address) && address == next.address) {
            panel_network_release();
            lv_label_set_text_static(network.message, "The address belongs to a saved PixLite.");
            return;
        }
    }
    network.candidate = next;
    network.address_conflict = network.address_failed = false;
    network.leased = true;
    if (!queue_network(NETWORK_APPLY)) {
        panel_network_release();
        network.leased = false;
        lv_label_set_text_static(network.message, "Could not start Ethernet change.");
    }
    set_network_controls();
}

static void update_network_address(const char *status)
{
    if (network.screen && strcmp(lv_label_get_text(network.active), status) != 0) {
        lv_label_set_text(network.active, status);
    }
}

static void finish_network_field(lv_event_t *event)
{
    if (!network.keypad) return;
    if (lv_event_get_code(event) == LV_EVENT_READY) {
        if (!network_authorized(NULL, admin.generation) || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
        char text[16];
        uint32_t address;
        if (!panel_ipv4_read(&network.ipv4,text,network.field>=2)) {
            lv_label_set_text_static(network.error, "Enter four octets from 0 to 255, without leading zeros.");
            return;
        }
        if(text[0] && (!panel_network_parse_ipv4(text,&address) || !panel_network_valid_field(network.field,address))){
            lv_label_set_text_static(network.error,network.field==1?"Subnet mask must be contiguous, /1 to /30.":"Enter a usable unicast address.");return;
        }
        strcpy(network.draft[network.field], text);
        lv_label_set_text(lv_obj_get_child(network.fields[network.field], 0), text[0] ? text : "None");
        touch_network_session();
    }
    lv_obj_del(network.keypad);
    network.keypad = NULL;
}

static const char *const network_fields[] = {"IPv4 address", "Subnet mask", "Gateway", "DNS"};

static void network_field_activity(lv_event_t *event)
{
    (void)event;
    if (network_authorized(NULL, admin.generation)) touch_network_session();
}

static void open_network_field(lv_event_t *event)
{
    if (network.screen == NULL || network.keypad || network.running || network.leased ||
        !network_authorized(NULL, admin.generation) || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS ||
        lv_dropdown_get_selected(network.mode) != 1) return;
    touch_network_session();
    network.field = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    network.keypad = lv_obj_create(network.screen);
    lv_obj_remove_style_all(network.keypad);
    lv_obj_set_size(network.keypad, 480, 480);
    lv_obj_set_style_bg_color(network.keypad, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(network.keypad, LV_OPA_COVER, 0);
    lv_obj_clear_flag(network.keypad, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(network.keypad, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(network.keypad);
    lv_label_set_text_static(title, network_fields[network.field]);
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    panel_ipv4_create(&network.ipv4,network.keypad,network.draft[network.field]);
    for(unsigned i=0;i<4;++i)lv_obj_add_event_cb(network.ipv4.octets[i],network_field_activity,LV_EVENT_VALUE_CHANGED,NULL);
    network.error = lv_label_create(network.keypad);
    lv_obj_set_width(network.error, 448);
    lv_obj_align(network.error, LV_ALIGN_TOP_MID, 0, 156);
    lv_label_set_text_static(network.error, network.field == 0 ? "Enter the IPv4 address." :
        network.field == 1 ? "Enter the subnet mask." : "Leave blank if unused.");
    lv_obj_t *keyboard = network.ipv4.keyboard;
    lv_obj_add_event_cb(keyboard,network_field_activity,LV_EVENT_VALUE_CHANGED,NULL);
    lv_obj_add_event_cb(keyboard, finish_network_field, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(keyboard, finish_network_field, LV_EVENT_CANCEL, NULL);
    for(unsigned i=0;i<4;++i)lv_obj_add_event_cb(network.ipv4.octets[i],finish_network_field,LV_EVENT_READY,NULL);
}

static void close_adar_ui(void)
{
    if (adar_ui.screen) lv_obj_del(adar_ui.screen);
    adar_ui.screen = adar_ui.keyboard = NULL;
}

static void finish_adar_name(lv_event_t *event)
{
    (void)event;
    if (adar_ui.keyboard) lv_obj_del(adar_ui.keyboard);
    adar_ui.keyboard = NULL;
    if (adar_ui.screen) lv_obj_clear_state(adar_ui.name, LV_STATE_FOCUSED);
}

static void adar_ui_activity(lv_event_t *event)
{
    (void)event;
    if (admin.generation && admin.generation == profile_auth_generation() && lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS)
        admin.activity = lv_tick_get();
}

static void edit_adar_name(lv_event_t *event)
{
    (void)event;
    if (!adar_ui.screen || adar_ui.keyboard || adar_ui.running || adar_ui.failed ||
        !admin.generation || admin.generation != profile_auth_generation() || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
    admin.activity = lv_tick_get();
    adar_ui.keyboard = panel_keyboard_create(adar_ui.screen,adar_ui.name,false);
    lv_obj_add_event_cb(adar_ui.keyboard, finish_adar_name, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(adar_ui.keyboard, finish_adar_name, LV_EVENT_CANCEL, NULL);
}

static void adar_policy_worker(void *context)
{
    (void)context;
    adar_ui.change.result = ESP_ERR_INVALID_STATE;
    const uint64_t now = network_now(NULL);
    if (now >= adar_ui.change.offered_ms && now - adar_ui.change.offered_ms < 5000 && panel_network_reserve()) {
        adar_ui.change.result = adar_policy_update(adar_ui.change.generation, adar_ui.change.epoch, &adar_ui.change.policy);
        panel_network_release();
    }
    atomic_store(&adar_ui.change.done, true);
    vTaskDelete(NULL);
}

static void poll_adar_ui(void)
{
    if (!adar_ui.running || !atomic_load(&adar_ui.change.done)) return;
    adar_ui.running = false;
    if (!adar_ui.screen) return;
    adar_ui.failed = adar_ui.change.result != ESP_OK || !adar_policy_read(&adar_ui.original);
    lv_label_set_text_static(adar_ui.message, adar_ui.failed ?
        "Unconfirmed. Close and reopen ADAR settings." : "Saved. Close settings before using Assistant.");
    set_button_enabled(adar_ui.save, !adar_ui.failed);
    set_button_enabled(adar_ui.toggle, !adar_ui.failed);
    set_button_enabled(adar_ui.name, !adar_ui.failed);
}

static void save_adar_ui(lv_event_t *event)
{
    (void)event;
    if (!adar_ui.screen || adar_ui.running || adar_ui.failed || adar_ui.keyboard || network.leased ||
        !admin.generation || admin.generation != profile_auth_generation() || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS ||
        admin.revision != panel_profile_revision()) return;
    adar_policy_t policy = {.enabled = lv_obj_has_state(adar_ui.toggle, LV_STATE_CHECKED)};
    snprintf(policy.name, sizeof(policy.name), "%s", lv_textarea_get_text(adar_ui.name));
    if (!adar_policy_valid(&policy)) { lv_label_set_text_static(adar_ui.message, "Enter a name of 1 to 32 English characters."); return; }
    admin.activity = lv_tick_get();
    adar_ui.change.policy = policy;
    adar_ui.change.generation = admin.generation;
    adar_ui.change.epoch = adar_ui.original.epoch;
    adar_ui.change.offered_ms = network_now(NULL);
    atomic_store(&adar_ui.change.done, false);
    adar_ui.running = true;
    set_button_enabled(adar_ui.save, false); set_button_enabled(adar_ui.toggle, false); set_button_enabled(adar_ui.name, false);
    lv_label_set_text_static(adar_ui.message, "Saving discovery settings...");
    if (xTaskCreate(adar_policy_worker, "adar-policy", 4096, NULL, 2, NULL) != pdPASS) {
        adar_ui.change.result = ESP_ERR_NO_MEM; atomic_store(&adar_ui.change.done, true);
    }
}

static void back_adar_ui(lv_event_t *event) { (void)event; close_adar_ui(); }

static void open_adar_ui(lv_event_t *event)
{
    (void)event;
    if (adar_ui.screen || adar_ui.running || network.running || network.leased || !network.screen ||
        !admin.generation || admin.generation != profile_auth_generation() || lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
    if (!adar_policy_read(&adar_ui.original)) { lv_label_set_text_static(network.message, "ADAR settings unavailable"); return; }
    admin.activity = lv_tick_get(); adar_ui.failed = false;
    adar_ui.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(adar_ui.screen); lv_obj_set_size(adar_ui.screen, 480, 480);
    lv_obj_set_style_bg_color(adar_ui.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(adar_ui.screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(adar_ui.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(adar_ui.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(adar_ui.screen);
    lv_label_set_text_static(title, "Panel discovery"); lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    adar_ui.toggle = lv_checkbox_create(adar_ui.screen);
    lv_obj_set_style_bg_color(adar_ui.toggle, lv_color_hex(interface_accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(adar_ui.toggle, lv_color_hex(interface_accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_checkbox_set_text(adar_ui.toggle, "Show in Advatek Assistant");
    lv_obj_set_size(adar_ui.toggle, 448, 48); lv_obj_align(adar_ui.toggle, LV_ALIGN_TOP_LEFT, 16, 80);
    if (adar_ui.original.enabled) lv_obj_add_state(adar_ui.toggle, LV_STATE_CHECKED);
    lv_obj_add_event_cb(adar_ui.toggle, adar_ui_activity, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *name_label = lv_label_create(adar_ui.screen);
    lv_label_set_text_static(name_label, "Name shown in Assistant"); lv_obj_align(name_label, LV_ALIGN_TOP_LEFT, 16, 145);
    adar_ui.name = lv_textarea_create(adar_ui.screen);
    lv_textarea_set_one_line(adar_ui.name, true); lv_textarea_set_max_length(adar_ui.name, 32);
    static char accepted[96]; for (unsigned i = 0; i < 95; ++i) accepted[i] = (char)(32 + i); accepted[95] = 0;
    lv_textarea_set_accepted_chars(adar_ui.name, accepted);
    lv_textarea_set_text(adar_ui.name, adar_ui.original.name);
    lv_obj_set_size(adar_ui.name, 448, 48); lv_obj_align(adar_ui.name, LV_ALIGN_TOP_LEFT, 16, 174);
    lv_obj_add_event_cb(adar_ui.name, edit_adar_name, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(adar_ui.name, adar_ui_activity, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *help = lv_label_create(adar_ui.screen);
    lv_obj_set_width(help, 448); lv_obj_set_style_text_font(help, panel_font(16), 0);
    lv_label_set_text_static(help, "Make this panel visible in Assistant.\nAssistant can change its IP without a code.\nUse Admin > PixLites to find controllers.");
    lv_obj_align(help, LV_ALIGN_TOP_LEFT, 16, 240);
    adar_ui.message = lv_label_create(adar_ui.screen); lv_obj_set_width(adar_ui.message, 448);
    lv_obj_set_style_text_font(adar_ui.message, panel_font(16), 0);
    lv_label_set_text_static(adar_ui.message, "Edits take effect only after Save."); lv_obj_align(adar_ui.message, LV_ALIGN_TOP_LEFT, 16, 308);
    adar_ui.save = menu_button(adar_ui.screen, "Save discovery settings", 300, 48);
    panel_footer_action(adar_ui.save, true);
    panel_primary(adar_ui.save);
    lv_obj_add_event_cb(adar_ui.save, save_adar_ui, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *back = menu_button(adar_ui.screen, "Back", 180, 44);
    panel_header_action(back); lv_obj_add_event_cb(back, back_adar_ui, LV_EVENT_SHORT_CLICKED, NULL);
    enter_page(adar_ui.screen);
}

static bool services_authorized(void)
{
    return network.screen && !network.running && !network.leased && !network.keypad &&
        admin.generation && admin.generation == profile_auth_generation() && lv_tick_elaps(admin.activity) < ADMIN_IDLE_MS;
}
static uint32_t services_remaining(void)
{
    const uint32_t elapsed = lv_tick_elaps(admin.activity);
    return elapsed < ADMIN_IDLE_MS ? ADMIN_IDLE_MS - elapsed : 0;
}
static void open_services(lv_event_t *event)
{
    (void)event;
    if (!services_authorized()) return;
    touch_network_session();
    const panel_services_ui_ops_t ops = {.authorized = services_authorized, .activity = touch_network_session,
        .remaining_ms = services_remaining, .button = menu_button, .primary = panel_primary,
        .background = PANEL_BACKGROUND, .text = PANEL_TEXT};
    panel_services_ui_open(network.screen, admin.generation, &ops);
}
static void open_network(lv_event_t *event)
{
    (void)event;
    if (factory_reset.screen || factory_reset.working || admin.language.screen) return;
    if (!network.available || network.screen || network.running || admin.saving || admin.cue_screen || admin.action_picker.screen || admin.colour_staging || admin.style.screen || admin.sleep.screen ||
        !admin.generation || admin.generation != profile_auth_generation() ||
        lv_tick_elaps(admin.activity) >= ADMIN_IDLE_MS) return;
    touch_network_session();
    atomic_store(&network.generation, admin.generation);
    network.screen = lv_obj_create(admin.surface);
    lv_obj_remove_style_all(network.screen);
    lv_obj_set_size(network.screen, 480, 480);
    lv_obj_set_style_bg_color(network.screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(network.screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(network.screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(network.screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(network.screen);
    lv_label_set_text_static(title, "Network settings");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *back = menu_button(network.screen, "Back", 96, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, network_back, LV_EVENT_SHORT_CLICKED, NULL);
    network.active = lv_label_create(network.screen);
    lv_obj_set_width(network.active, 448);
    lv_label_set_text(network.active, lv_label_get_text(more.address));
    lv_obj_align(network.active, LV_ALIGN_TOP_MID, 0, 69);
    network.mode = lv_dropdown_create(network.screen);
    lv_dropdown_set_options_static(network.mode, "Automatic (DHCP / AutoIP)\nStatic IPv4");
    lv_obj_set_size(network.mode, 448, 44);
    lv_obj_align(network.mode, LV_ALIGN_TOP_MID, 0, 103);
    lv_obj_add_event_cb(network.mode, network_action, LV_EVENT_VALUE_CHANGED, NULL);
    for (size_t i = 0; i < 4; ++i) {
        lv_obj_t *label = lv_label_create(network.screen);
        lv_label_set_text_static(label, network_fields[i]);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 16, 165 + i * 50);
        network.fields[i] = menu_button(network.screen, "", 280, 44);
        lv_obj_align(network.fields[i], LV_ALIGN_TOP_RIGHT, -16, 154 + i * 50);
        lv_obj_add_event_cb(network.fields[i], open_network_field, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
    }
    network.message = lv_label_create(network.screen);
    lv_obj_set_width(network.message, 448);
    lv_obj_set_style_text_align(network.message, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(network.message, LV_ALIGN_TOP_MID, 0, 360);
    lv_label_set_text_static(network.message, network.adar_owned ? "Assistant IP change in progress." : network.web_owned ? "Browser trial. Confirm in the web interface." : network.leased ? "Restore failed. Choose Roll back to try again." :
        network.state.phase == PANEL_NETWORK_STORAGE_UNKNOWN ? "Saved settings require recovery" :
        "Use a reserved address on your wired network.");
    network.apply = menu_button(network.screen, "Apply network", 184, 48);
    panel_footer_action(network.apply, true);
    panel_primary(network.apply);
    network.adar_button = menu_button(network.screen, "Panel discovery", 128, 48);
    panel_footer_action(network.adar_button, false);
    lv_obj_add_event_cb(network.adar_button, open_adar_ui, LV_EVENT_SHORT_CLICKED, NULL);
    network.services_button = menu_button(network.screen, "Services", 112, 48);
    lv_obj_align(network.services_button, LV_ALIGN_BOTTOM_LEFT, 156, -16);
    lv_obj_add_event_cb(network.services_button, open_services, LV_EVENT_SHORT_CLICKED, NULL);
    network.keep = menu_button(network.screen, "Keep settings", 200, 48);
    panel_footer_action(network.keep, true);
    panel_primary(network.keep);
    network.rollback = menu_button(network.screen, "Roll back", 200, 48);
    panel_footer_action(network.rollback, false);
    lv_obj_add_event_cb(network.apply, network_action, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(network.keep, network_action, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(network.rollback, network_action, LV_EVENT_SHORT_CLICKED, NULL);
    sync_network_draft();
    set_network_controls();
}

static bool colour_can_act(void) { return operator_can_act() && !waking && !panel_demo_enabled(); }
static bool colour_busy(void) { return network.leased || cue_playback.pending || cue_playback.running || admin.saving; }

static void report_colour_output(const profile_controller_t *controller,
    const pixlite_colour_selection_t *selection, const char *message)
{
    portENTER_CRITICAL(&last_action_lock);
    last_action.group_count = 0;
    last_action.group_name[0] = 0;
    last_action.controller = *controller;
    last_action.binding = (profile_cue_playback_t){0};
    last_action.action = PIXLITE_ACTION_COLOUR;
    last_action.colour = *selection;
    last_action.message = message;
    last_action.revision = cue_ui->profile.revision;
    last_action.generation = profile_auth_generation();
    portEXIT_CRITICAL(&last_action_lock);
    more.result_page = 0;
    sync_last_action();
}

static void open_colour(lv_event_t *event)
{
    (void)event;
    if (!colour_can_act() || colour_busy()) return;
    close_media();
    close_devices();
    const panel_colour_ui_ops_t ops = {.can_act = colour_can_act, .busy = colour_busy, .report_output = report_colour_output,
        .button = menu_button, .primary = panel_primary, .notice = controller_notice,
        .background = PANEL_BACKGROUND, .text = PANEL_TEXT, .accent = interface_accent, .line = PANEL_LINE,
        .navigation = colour_navigation};
    release_cue_widgets();
    panel_colour_ui_open(lv_scr_act(), &cue_ui->profile, &ops);
    colour_navigation();
}

static void draw_media(lv_obj_t *screen)
{
    media.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(media.surface);
    lv_obj_set_size(media.surface, 480, 480);
    lv_obj_set_style_bg_color(media.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(media.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(media.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(media.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    media.title = lv_label_create(media.surface);
    lv_label_set_text_static(media.title, "Scenes & playlists");
    lv_obj_set_width(media.title, 280);
    lv_label_set_long_mode(media.title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(media.title, panel_font(20), 0);
    lv_obj_align(media.title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *back = menu_button(media.surface, "Back", 96, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, media_back, LV_EVENT_SHORT_CLICKED, NULL);
    media.target = lv_dropdown_create(media.surface);
    lv_obj_set_size(media.target, 448, 48);
    lv_obj_align(media.target, LV_ALIGN_TOP_LEFT, 16, 52);
    lv_obj_add_event_cb(media.target, read_media, LV_EVENT_VALUE_CHANGED, NULL);
    media.output = menu_button(media.surface, "Output controls", 160, 48);
    lv_obj_align(media.output, LV_ALIGN_TOP_LEFT, 16, 368);
    lv_obj_t *output_caption = lv_obj_get_child(media.output, 0);
    lv_obj_set_width(output_caption, 120);
    lv_label_set_long_mode(output_caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(output_caption, panel_font(14), 0);
    lv_obj_set_style_text_align(output_caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(output_caption, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_align(panel_image(media.output, &art_sliders_h, PANEL_MUTED), LV_ALIGN_LEFT_MID, 6, 0);
    lv_obj_add_event_cb(media.output, open_media_output, LV_EVENT_SHORT_CLICKED, NULL);
    media.scenes = menu_button(media.surface, "Scenes", 164, 48);
    media.playlists = menu_button(media.surface, "Playlists", 164, 48);
    lv_obj_align(media.scenes, LV_ALIGN_TOP_LEFT, 16, 104);
    lv_obj_align(media.playlists, LV_ALIGN_TOP_LEFT, 188, 104);
    lv_obj_t *tabs[] = {media.scenes, media.playlists};
    for (size_t i = 0; i < 2; ++i) {
        lv_obj_set_style_radius(tabs[i], 0, 0);
        lv_obj_set_style_bg_opa(tabs[i], LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_side(tabs[i], LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(tabs[i], 2, LV_STATE_CHECKED);
        lv_obj_set_style_border_color(tabs[i], lv_color_hex(interface_accent), LV_STATE_CHECKED);
        lv_obj_add_event_cb(tabs[i], media_control, LV_EVENT_SHORT_CLICKED, NULL);
    }
    media.list = lv_obj_create(media.surface);
    lv_obj_remove_style_all(media.list);
    lv_obj_set_size(media.list, 448, 152);
    lv_obj_set_scroll_dir(media.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(media.list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(media.list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(media.list, 4, 0);
    lv_obj_align(media.list, LV_ALIGN_TOP_MID, 0, 156);
    media.previous = panel_button(media.surface, 48, 48);
    media.next = panel_button(media.surface, 48, 48);
    lv_obj_t *previous_icon = panel_image(media.previous, &art_chevron_left, PANEL_MUTED);
    lv_obj_center(previous_icon);
    lv_obj_center(panel_image(media.next, &art_chevron_right, PANEL_MUTED));
    media_header_refresh(media.surface, read_media);
    lv_obj_align(media.previous, LV_ALIGN_TOP_LEFT, 360, 104);
    lv_obj_align(media.next, LV_ALIGN_TOP_RIGHT, -16, 104);
    lv_obj_add_event_cb(media.previous, media_control, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(media.next, media_control, LV_EVENT_SHORT_CLICKED, NULL);
    media.status = lv_label_create(media.surface);
    lv_obj_set_size(media.status, 448, 48);
    lv_label_set_long_mode(media.status, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(media.status, panel_font(14), 0);
    lv_obj_set_style_text_align(media.status, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(media.status, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_align(media.status, LV_ALIGN_TOP_MID, 0, 312);
    media.repeat = menu_button(media.surface, "Repeat: Loop", 136, 48);
    lv_obj_t *repeat_caption = lv_obj_get_child(media.repeat, 0);
    lv_obj_set_width(repeat_caption, 120);
    lv_label_set_long_mode(repeat_caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(repeat_caption, panel_font(14), 0);
    lv_obj_set_style_text_align(repeat_caption, LV_TEXT_ALIGN_CENTER, 0);
    media.loop = true;
    lv_obj_add_event_cb(media.repeat, open_media_repeat, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_align(media.repeat, LV_ALIGN_TOP_LEFT, 124, 368);
    media.play = menu_button(media.surface, "Play", 196, 48);
    panel_primary(media.play);
    lv_obj_align(panel_image(media.play, &art_play, panel_accent_ink(interface_accent)), LV_ALIGN_LEFT_MID, 34, 0);
    lv_obj_align(media.play, LV_ALIGN_TOP_RIGHT, -16, 368);
    lv_obj_add_event_cb(media.play, play_selected_media, LV_EVENT_SHORT_CLICKED, NULL);
    render_media_list(false);
}

static struct {
    lv_obj_t *surface;
    lv_obj_t *pin;
    lv_obj_t *message;
    unsigned char entered[8];
    size_t length;
    bool verifying;
    struct {
        unsigned char code[8];
        size_t length;
        unsigned policy_generation;
        unsigned accepted_generation;
        profile_auth_result_t result;
        atomic_bool done;
    } attempt;
} operator_lock;

static void clear_operator_entry(void)
{
    mbedtls_platform_zeroize(operator_lock.entered, sizeof(operator_lock.entered));
    operator_lock.length = 0;
    lv_label_set_text_static(operator_lock.pin, "");
}

static void lock_operator(lv_event_t *event)
{
    (void)event;
    if (!operator_policy.enabled || operator_locked || !cue_ui->profile.controller_count) return;
    wait_for_pointer_release();
    close_admin();
    close_web_access();
    cancel_cue_confirmation();
    close_media();
    close_devices();
    hide_last_action();
    clear_operator_entry();
    lv_label_set_text_static(operator_lock.message, "Enter the touchscreen passcode");
    operator_locked = true;
    hide_navigation();
    lv_obj_clear_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN);
}

static void sync_operator_lock(void)
{
    const profile_operator_policy_t current = profile_operator_policy();
    const bool configured = cue_ui->profile.controller_count > 0;
    const bool changed = current.generation != operator_policy.generation || configured != operator_configured;
    operator_policy = current;
    operator_configured = configured;
    if (changed) {
        const bool show_lock = current.enabled && configured;
        if (show_lock) lv_obj_clear_flag(more.lock, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(more.lock, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(more.sleep, show_lock ? 218 : 448);
        lv_obj_align(more.sleep, show_lock ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_MID, show_lock ? 16 : 0, 84);
    }
    if (!configured || !current.enabled) {
        if (operator_locked) {
            wait_for_pointer_release();
            clear_operator_entry();
            operator_locked = false;
            lv_obj_add_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN);
        }
    } else if (changed || (current.auto_lock_seconds &&
        lv_disp_get_inactive_time(lv_obj_get_disp(operator_lock.surface)) >= current.auto_lock_seconds * 1000U)) {
        if (operator_locked && changed) {
            clear_operator_entry();
            lv_label_set_text_static(operator_lock.message, "Enter the touchscreen passcode");
        }
        lock_operator(NULL);
    }
    if (!operator_lock.verifying || !atomic_load(&operator_lock.attempt.done)) return;
    operator_lock.verifying = false;
    if (!operator_locked || operator_lock.attempt.policy_generation != current.generation) return;
    const profile_auth_result_t result = operator_lock.attempt.result;
    if (result == PROFILE_AUTH_ACCEPTED && operator_lock.attempt.accepted_generation == current.generation) {
        wait_for_pointer_release();
        operator_locked = false;
        lv_obj_add_flag(operator_lock.surface, LV_OBJ_FLAG_HIDDEN);
        lv_disp_trig_activity(lv_obj_get_disp(operator_lock.surface));
    } else {
        lv_label_set_text_static(operator_lock.message, result == PROFILE_AUTH_COOLDOWN ? "Wait 30 seconds before trying again" :
            result == PROFILE_AUTH_UNAVAILABLE ? "Touchscreen passcode unavailable. Use web Admin settings." : "Passcode refused");
    }
}

static void verify_operator(void *context)
{
    (void)context;
    operator_lock.attempt.result = profile_operator_attempt(operator_lock.attempt.code, operator_lock.attempt.length,
        &operator_lock.attempt.accepted_generation);
    mbedtls_platform_zeroize(operator_lock.attempt.code, sizeof(operator_lock.attempt.code));
    atomic_store(&operator_lock.attempt.done, true);
    vTaskDelete(NULL);
}

static void operator_key(lv_event_t *event)
{
    if (!operator_locked || operator_lock.verifying) return;
    const char *key = lv_event_get_user_data(event);
    if (strcmp(key, "Unlock") == 0) {
        if (operator_lock.length < 4) {
            lv_label_set_text_static(operator_lock.message, "Enter four to eight digits");
            return;
        }
        memcpy(operator_lock.attempt.code, operator_lock.entered, operator_lock.length);
        operator_lock.attempt.length = operator_lock.length;
        operator_lock.attempt.policy_generation = operator_policy.generation;
        clear_operator_entry();
        lv_label_set_text_static(operator_lock.message, "Checking passcode");
        atomic_store(&operator_lock.attempt.done, false);
        operator_lock.verifying = true;
        if (xTaskCreate(verify_operator, "panel-unlock", 4096, NULL, 2, NULL) != pdPASS) {
            mbedtls_platform_zeroize(operator_lock.attempt.code, sizeof(operator_lock.attempt.code));
            operator_lock.verifying = false;
            lv_label_set_text_static(operator_lock.message, "Touchscreen unlock unavailable");
        }
        return;
    }
    if (strcmp(key, "Delete") == 0) {
        if (operator_lock.length) operator_lock.entered[--operator_lock.length] = 0;
    } else if (operator_lock.length < sizeof(operator_lock.entered)) {
        operator_lock.entered[operator_lock.length++] = (unsigned char)key[0];
    }
    char mask[sizeof(operator_lock.entered) + 1] = {0};
    memset(mask, '*', operator_lock.length);
    lv_label_set_text(operator_lock.pin, mask);
}

static void draw_operator_lock(lv_obj_t *screen)
{
    operator_lock.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(operator_lock.surface);
    lv_obj_set_size(operator_lock.surface, 480, 480);
    lv_obj_set_style_bg_color(operator_lock.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(operator_lock.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(operator_lock.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(operator_lock.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *title = lv_label_create(operator_lock.surface);
    lv_label_set_text_static(title, "Unlock panel");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    operator_lock.pin = lv_label_create(operator_lock.surface);
    lv_obj_set_width(operator_lock.pin,448);lv_obj_set_style_text_align(operator_lock.pin,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_align(operator_lock.pin, LV_ALIGN_TOP_MID, 0, 79);
    operator_lock.message = lv_label_create(operator_lock.surface);
    lv_obj_set_width(operator_lock.message, 448);
    lv_obj_set_style_text_align(operator_lock.message, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(operator_lock.message, LV_ALIGN_TOP_LEFT, 16, 114);
    static const char *const keys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Delete", "0", "Unlock"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        lv_obj_t *button = menu_button(operator_lock.surface, i==9?LV_SYMBOL_BACKSPACE:keys[i], 98, 52);
        if(i==11)panel_primary(button);
        lv_obj_align(button, LV_ALIGN_TOP_LEFT, 83 + (i % 3) * 108, 158 + (i / 3) * 62);
        lv_obj_add_event_cb(button, operator_key, LV_EVENT_SHORT_CLICKED, (void *)keys[i]);
    }
}

static void close_last_action(lv_event_t *event)
{
    (void)event;
    if (more.result_next) {lv_obj_del(more.result_next); more.result_next=NULL;}
    wait_for_pointer_release();
    hide_last_action();
}

static void draw_more(lv_obj_t *screen)
{

    more.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(more.surface);
    lv_obj_set_size(more.surface, 480, 480);
    lv_obj_set_style_bg_color(more.surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(more.surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(more.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(more.surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *title = lv_label_create(more.surface);
    lv_label_set_text_static(title, "More");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *back = menu_button(more.surface, "Back", 112, 44);
    panel_header_action(back);
    lv_obj_add_event_cb(back, toggle_more, LV_EVENT_SHORT_CLICKED, NULL);

    more.sleep = menu_button(more.surface, "Sleep screen", 448, 64);
    lv_obj_align(more.sleep, LV_ALIGN_TOP_MID, 0, 84);
    lv_obj_align(panel_image(more.sleep, &art_moon, PANEL_TEXT), LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_add_event_cb(more.sleep, sleep_clicked, LV_EVENT_SHORT_CLICKED, NULL);
    more.lock = menu_button(more.surface, "Lock screen", 218, 64);
    lv_obj_align(more.lock, LV_ALIGN_TOP_RIGHT, -16, 84);
    lv_obj_add_flag(more.lock, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(more.lock, lock_operator, LV_EVENT_SHORT_CLICKED, NULL);

    lv_obj_t *web = menu_button(more.surface, "Configure in browser", 448, 88);
    lv_obj_align(web, LV_ALIGN_TOP_MID, 0, 160);
    lv_obj_align(lv_obj_get_child(web, 0), LV_ALIGN_TOP_LEFT, 16, 16);
    more.address = lv_label_create(web);
    lv_obj_set_style_text_font(more.address, panel_font(20), 0);
    lv_label_set_long_mode(more.address, LV_LABEL_LONG_DOT);
    lv_obj_set_width(more.address, 376);
    lv_obj_align(more.address, LV_ALIGN_TOP_LEFT, 16, 40);
    lv_obj_t *web_hint = lv_label_create(web);
    lv_label_set_text_static(web_hint, "Web access details");
    lv_obj_set_style_text_color(web_hint, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_align(web_hint, LV_ALIGN_TOP_LEFT, 16, 64);
    lv_obj_set_style_text_font(web_hint, panel_font(14), 0);
    lv_obj_align(panel_image(web, &art_chevron_right, PANEL_MUTED), LV_ALIGN_RIGHT_MID, -16, 0);
    lv_obj_add_event_cb(web, open_web_access, LV_EVENT_SHORT_CLICKED, NULL);

    lv_obj_t *settings = menu_button(more.surface, "Admin settings", 448, 60);
    lv_obj_align(settings, LV_ALIGN_TOP_MID, 0, 260);
    lv_obj_set_style_bg_opa(settings, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_side(settings, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_align(lv_obj_get_child(settings, 0), LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_align(panel_image(settings, &art_chevron_right, PANEL_MUTED), LV_ALIGN_RIGHT_MID, -16, 0);
    lv_obj_add_event_cb(settings, open_admin, LV_EVENT_SHORT_CLICKED, NULL);

    more.last = menu_button(more.surface, "Last action", 448, 60);
    lv_obj_align(more.last, LV_ALIGN_TOP_MID, 0, 332);
    lv_obj_set_style_bg_opa(more.last, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_side(more.last, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_align(lv_obj_get_child(more.last, 0), LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_align(panel_image(more.last, &art_chevron_right, PANEL_MUTED), LV_ALIGN_RIGHT_MID, -16, 0);
    lv_obj_add_flag(more.last, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(more.last, show_last_action, LV_EVENT_SHORT_CLICKED, NULL);

    more.result_surface = lv_obj_create(more.surface);
    lv_obj_remove_style_all(more.result_surface);
    lv_obj_set_size(more.result_surface, 480, 480);
    lv_obj_set_style_bg_color(more.result_surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(more.result_surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(more.result_surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(more.result_surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *result_title = lv_label_create(more.result_surface);
    lv_label_set_text_static(result_title, "Last action");
    lv_obj_set_style_text_font(result_title, panel_font(20), 0);
    lv_obj_align(result_title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *result_back = menu_button(more.result_surface, "Back", 112, 44);
    panel_header_action(result_back);
    lv_obj_add_event_cb(result_back, close_last_action, LV_EVENT_SHORT_CLICKED, NULL);
    more.result_detail = lv_label_create(more.result_surface);
    lv_obj_set_width(more.result_detail, 448);
    lv_obj_set_style_text_font(more.result_detail, panel_font(20), 0);
    lv_obj_align(more.result_detail, LV_ALIGN_TOP_LEFT, 16, 96);

    more.access_surface = lv_obj_create(more.surface);
    lv_obj_remove_style_all(more.access_surface);
    lv_obj_set_size(more.access_surface, 480, 480);
    lv_obj_set_style_bg_color(more.access_surface, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(more.access_surface, LV_OPA_COVER, 0);
    lv_obj_clear_flag(more.access_surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(more.access_surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *access_title = lv_label_create(more.access_surface);
    lv_label_set_text_static(access_title, "Configure in browser");
    lv_obj_set_style_text_font(access_title, panel_font(20), 0);
    lv_obj_align(access_title, LV_ALIGN_TOP_LEFT, 16, 16);
    lv_obj_t *access_back = menu_button(more.access_surface, "Back", 112, 44);
    panel_header_action(access_back);
    lv_obj_add_event_cb(access_back, back_from_web_access, LV_EVENT_SHORT_CLICKED, NULL);
    more.access_address = lv_label_create(more.access_surface);
    lv_obj_set_width(more.access_address, 448);
    lv_obj_set_style_text_align(more.access_address, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(more.access_address, panel_font(20), 0);
    lv_obj_align(more.access_address, LV_ALIGN_TOP_MID, 0, 146);
    more.access_network = lv_label_create(more.access_surface);
    lv_obj_set_width(more.access_network, 448);
    lv_obj_set_style_text_align(more.access_network, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(more.access_network, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_align(more.access_network, LV_ALIGN_TOP_MID, 0, 181);
    more.code = lv_label_create(more.access_surface);
    lv_obj_set_style_text_font(more.code, panel_font(20), 0);
    lv_obj_align(more.code, LV_ALIGN_TOP_MID, 0, 246);
    more.reveal = menu_button(more.access_surface, "Show setup code", 228, 52);
    lv_obj_align(more.reveal, LV_ALIGN_TOP_MID, 0, 231);
    lv_obj_add_event_cb(more.reveal, show_code, LV_EVENT_SHORT_CLICKED, more.code);
}

enum { NAV_CUES, NAV_DEVICES, NAV_CONTROLS, NAV_COLOUR, NAV_MORE, NAV_COUNT };
static struct { lv_obj_t *bar, *buttons[NAV_COUNT]; unsigned mask, active; } navigation;
static const char *const navigation_labels[] = {"Cues", "Devices", "Controls", "Colour", "More"};
static const lv_img_dsc_t *const navigation_icons[] = {&art_th_large, &art_server, &art_sliders_h, &art_palette, &art_cog};

static void hide_navigation(void)
{
    if (navigation.bar) lv_obj_add_flag(navigation.bar, LV_OBJ_FLAG_HIDDEN);
}

static bool visible(lv_obj_t *object) { return object && lv_obj_is_visible(object); }

static bool operator_view_blocked(void)
{
    return !cue_ui || !cue_ui->profile.controller_count || panel_demo_enabled() || !operator_can_act() || waking ||
        visible(setup.surface) || visible(operator_lock.surface) ||
        visible(admin.surface) || network.screen || network.leased || admin.saving ||
        osc_waiting || cue_playback.pending || cue_playback.running || media.choosing_binding ||
        media.output_sheet || media.repeat_sheet || media.power.sheet || media.intensity.sheet || media.diagnostics ||
        panel_colour_ui_modal() || visible(more.access_surface) || visible(more.result_surface);
}

static bool navigation_blocked(void)
{
    return operator_view_blocked() || visible(wake_screen);
}

#if defined(ESP_PLATFORM) || defined(PANEL_OSC_UI_TEST)
static const profile_cue_playback_t *find_osc_binding(const char *id, size_t *page, size_t *index)
{
    if (!panel_osc_find_cue(&cue_ui->profile, id, page, index)) return NULL;
    const size_t slot = *page * PROFILE_MAX_CUES + *index;
    if (cue_ui->media_generation == profile_auth_generation() && cue_ui->media_missing[slot]) return NULL;
    return panel_profile_cue_playback(&cue_ui->profile, *page, *index);
}

static void poll_osc(lv_timer_t *timer)
{
    (void)timer;
    static struct {
        char id[PROFILE_CUE_ID_BYTES];
        unsigned osc_generation, auth_generation;
        uint32_t revision;
        int64_t deadline;
    } queued;

    char ip[16], id[PROFILE_CUE_ID_BYTES];
    const bool wired = board_ethernet_ch390_link_up() && board_ethernet_ch390_get_ip(ip, sizeof(ip));
    const bool ready = wired && cue_ui && cue_ui->profile.controller_count && !panel_demo_enabled() &&
        source_allowed(PG_OSC) && !visible(setup.surface) &&
        !visible(admin.surface) && !admin.colour_staging && !network.screen && !network.leased &&
        !admin.saving && !media.choosing_binding &&
        cue_ui->profile.revision == panel_profile_revision();
    const int64_t now = esp_timer_get_time();
    const unsigned authorization = profile_auth_generation();
    if (osc_waiting && (!ready || now >= queued.deadline || queued.revision != cue_ui->profile.revision ||
        queued.auth_generation != authorization || !panel_osc_generation_matches(queued.osc_generation))) {
        osc_waiting = false;
    }

    size_t page, index;
    unsigned generation;
    if (panel_osc_receive(wired ? ip : NULL, ready ? id : NULL, &generation) && find_osc_binding(id, &page, &index)) {
        // Supersede an unconfirmed local cue and any queued colour edits. A
        // worker already using the controller link must release it first.
        osc_waiting = true;
        strcpy(queued.id, id);
        queued.osc_generation = generation;
        queued.auth_generation = authorization;
        queued.revision = cue_ui->profile.revision;
        queued.deadline = now + PIXLITE_FOREGROUND_TIMEOUT_US;
        cancel_cue_confirmation();
        wait_for_pointer_release();
        close_media();
        close_devices();
        close_web_access();
        hide_last_action();
        lv_obj_add_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
        if (!operator_locked && !waking) change_cue_page(page, page > cue_ui->index ? 1 : -1);
        sync_navigation();
    }
    if (!osc_waiting || cue_playback.running || panel_colour_ui_reading()) return;
    osc_waiting = false;
    const profile_cue_playback_t *binding = find_osc_binding(queued.id, &page, &index);
    if (!binding || !panel_osc_generation_matches(queued.osc_generation)) return;
    prepare_playback(PG_OSC, cue_ui->profile.pages[page].cues[index].label, binding);
    if (cue_playback.pending) {
        cancel_cue_confirmation();
        start_cue_playback(PG_OSC);
    }
}
#endif

static void sync_navigation(void)
{
    if (!navigation.bar) return;
    if (navigation_blocked()) { lv_obj_add_flag(navigation.bar, LV_OBJ_FLAG_HIDDEN); return; }
    const unsigned active = panel_colour_ui_is_open() ? NAV_COLOUR : visible(more.surface) ? NAV_MORE :
        media_is_open() ? NAV_CONTROLS : visible(devices.surface) ? NAV_DEVICES : NAV_CUES;
    const bool show[NAV_COUNT] = {true, cue_ui->profile.controller_count > 1, true, cue_ui->profile.colour_page_enabled, true};
    unsigned count = 0, column = 0, mask = 0;
    for (unsigned i = 0; i < NAV_COUNT; ++i) { count += show[i]; if (show[i]) mask |= 1u << i; }
    const bool changed = navigation.mask != mask || navigation.active != active;
    navigation.mask = mask; navigation.active = active;
    for (unsigned i = 0; changed && i < NAV_COUNT; ++i) {
        lv_obj_t *button = navigation.buttons[i];
        if (!show[i]) { lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
        const unsigned left = column * 480 / count;
        lv_obj_set_pos(button, left, 0);
        lv_obj_set_width(button, (++column * 480 / count) - left);
        if (i == active) lv_obj_add_state(button, LV_STATE_CHECKED);
        else lv_obj_clear_state(button, LV_STATE_CHECKED);
    }
    lv_obj_clear_flag(navigation.bar, LV_OBJ_FLAG_HIDDEN);
    if (lv_obj_get_index(navigation.bar) + 1 != lv_obj_get_child_cnt(lv_obj_get_parent(navigation.bar)))
        lv_obj_move_foreground(navigation.bar);
}

static void navigate_operator(lv_event_t *event)
{
    if (navigation_blocked() || !visible(lv_event_get_target(event))) return;
    const unsigned destination = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    const char *selected = panel_colour_ui_selected_mac();
    if (selected) snprintf(operator_target, sizeof(operator_target), "%s", selected);
    else if (media_is_open() && lv_dropdown_get_selected(media.target) < cue_ui->profile.controller_count)
        snprintf(operator_target, sizeof(operator_target), "%s", cue_ui->profile.controllers[lv_dropdown_get_selected(media.target)].mac);
    size_t target = 0;
    for (size_t i = 0; i < cue_ui->profile.controller_count; ++i)
        if (!strcmp(operator_target, cue_ui->profile.controllers[i].mac)) target = i;
    if (destination == NAV_COLOUR && !cue_ui->profile.colour_page_enabled) return;
    panel_colour_ui_close();
    close_media();
    close_devices();
    close_web_access();
    lv_obj_add_flag(more.surface, LV_OBJ_FLAG_HIDDEN);
    if (destination == NAV_DEVICES) open_devices(NULL);
    else if (destination == NAV_CONTROLS) show_media(target);
    else if (destination == NAV_COLOUR) open_colour(NULL);
    else if (destination == NAV_MORE) toggle_more(NULL);
    sync_navigation();
}

static void identify_tick(lv_timer_t *timer);
static void navigation_tick(lv_timer_t *timer) { poll_device_scan(); sync_navigation(); identify_tick(timer); }

/* Advatek's neutral-charcoal, asymmetric product composition. Two geometric
 * planes and one travelling edge light use no images beyond the existing logo,
 * no large radius masks, no extra timer and no persistent child objects. */
enum { IDENTIFY_BACKGROUND = 0x202026 };
static void draw_identification(lv_event_t *event)
{
    lv_draw_ctx_t *context=lv_event_get_draw_ctx(event);
    const lv_color_t accent=lv_color_hex(interface_accent);
    lv_draw_rect_dsc_t surface;lv_draw_rect_dsc_init(&surface);
    const lv_point_t rear[]={{310,0},{479,0},{479,479},{0,479}};
    surface.bg_color=lv_color_hex(0x25252B);lv_draw_polygon(context,&surface,rear,4);
    const lv_point_t front[]={{479,152},{479,479},{152,479}};
    surface.bg_color=lv_color_hex(0x2B2B31);lv_draw_polygon(context,&surface,front,3);
    lv_draw_line_dsc_t edge;lv_draw_line_dsc_init(&edge);edge.color=accent;edge.width=1;edge.opa=44;
    const lv_point_t top={479,152},bottom={152,479};lv_draw_line(context,&edge,&top,&bottom);
    /* The highlight enters and leaves outside the visible edge, with a short
     * graduated trail instead of flashing or changing the backlight. */
    const int travel=(int)(identify_elapsed%2800)*460/2800-64;
    for(int i=0;i<8;++i){
        const int at=travel-i*8;
        if(at<0||at>319)continue;
        const lv_point_t start={479-at,152+at},end={471-at,160+at};
        edge.width=i<2?2:1;edge.opa=(lv_opa_t)(220-i*26);lv_draw_line(context,&edge,&start,&end);
    }
    lv_draw_img_dsc_t logo;lv_draw_img_dsc_init(&logo);logo.recolor=lv_color_hex(0xFFFFFF);logo.recolor_opa=LV_OPA_COVER;
    lv_area_t area={40,44,231,82};lv_draw_img(context,&logo,&area,&art_advatek_setup_logo);
    /* Keep the identification copy clear of the moving accent edge. */
    surface.bg_color=lv_color_hex(IDENTIFY_BACKGROUND);area=(lv_area_t){32,190,447,324};lv_draw_rect(context,&surface,&area);
    surface.bg_color=accent;area=(lv_area_t){40,174,71,176};lv_draw_rect(context,&surface,&area);
    lv_draw_label_dsc_t label;lv_draw_label_dsc_init(&label);label.font=panel_font(16);label.color=lv_color_hex(0xC0C0C5);
    area=(lv_area_t){40,202,439,226};lv_draw_label(context,&label,&area,panel_translate("Identify panel"),NULL);
    label.font=lv_txt_get_width(identify_name,strlen(identify_name),panel_font(26),0,LV_TEXT_FLAG_NONE)>720?panel_font(20):panel_font(26);
    label.color=lv_color_hex(PANEL_TEXT);
    area=(lv_area_t){40,237,439,320};lv_draw_label(context,&label,&area,identify_name,NULL);
    label.font=panel_font(14);label.color=lv_color_hex(0xA4A4AD);
    area=(lv_area_t){40,374,300,395};lv_draw_label(context,&label,&area,"YC-SM43P",NULL);
    edge.color=lv_color_hex(0x47474F);edge.opa=LV_OPA_COVER;edge.width=1;
    const lv_point_t rail_start={40,432},rail_end={359,432};lv_draw_line(context,&edge,&rail_start,&rail_end);
    surface.bg_color=accent;area=(lv_area_t){40,431,40+(lv_coord_t)(320u*(PANEL_IDENTIFY_MS-identify_elapsed)/PANEL_IDENTIFY_MS),433};
    lv_draw_rect(context,&surface,&area);
    char remaining[8];snprintf(remaining,sizeof(remaining),"%u s",(PANEL_IDENTIFY_MS-identify_elapsed+999)/1000);
    label.align=LV_TEXT_ALIGN_RIGHT;area=(lv_area_t){380,422,439,444};lv_draw_label(context,&label,&area,remaining,NULL);
}

static void identify_tick(lv_timer_t *timer)
{
    (void)timer;
    const panel_identify_phase_t phase = panel_identify_tick((uint64_t)esp_timer_get_time() / 1000,
        profile_auth_generation(), &identify_elapsed);
    if (phase == PANEL_IDENTIFY_BUSY) return;
    if (phase == PANEL_IDENTIFY_ACTIVE && !identify_surface) {
        for (lv_indev_t *input = lv_indev_get_next(NULL); input; input = lv_indev_get_next(input))
            lv_indev_wait_release(input);
        identify_surface = lv_obj_create(lv_layer_top());
        if (!identify_surface) { panel_identify_cancel(); return; }
        identify_frame = UINT32_MAX;
        adar_policy_t policy;
        snprintf(identify_name, sizeof(identify_name), "%s", adar_policy_read(&policy) ? policy.name : "Advatek Touch Panel");
        lv_obj_remove_style_all(identify_surface);
        lv_obj_set_pos(identify_surface, 0, 0); lv_obj_set_size(identify_surface, 480, 480);
        lv_obj_clear_flag(identify_surface, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(identify_surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_set_style_bg_color(identify_surface, lv_color_hex(IDENTIFY_BACKGROUND), 0);
        lv_obj_set_style_bg_opa(identify_surface, LV_OPA_COVER, 0);
        lv_obj_add_event_cb(identify_surface, draw_identification, LV_EVENT_DRAW_MAIN, NULL);
        sync_backlight();
    }
    if (phase == PANEL_IDENTIFY_ACTIVE && identify_surface) {
        /* At most 25 visual updates/second on the shared 20 ms timer. */
        if (identify_elapsed / 40 != identify_frame) {
            identify_frame = identify_elapsed / 40;
            lv_obj_invalidate(identify_surface);
        }
    } else if (identify_surface) {
        lv_obj_del(identify_surface); identify_surface = NULL;
        for (lv_indev_t *input = lv_indev_get_next(NULL); input; input = lv_indev_get_next(input))
            lv_indev_wait_release(input);
        sync_backlight();
    }
}

/* Draw the fixed icon and caption without ten persistent LVGL child objects. */
static void draw_navigation_button(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    const unsigned index = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    const bool active = lv_obj_has_state(button, LV_STATE_CHECKED);
    lv_area_t area; lv_obj_get_coords(button, &area);
    lv_draw_ctx_t *context = lv_event_get_draw_ctx(event);
    if (active || lv_obj_has_state(button, LV_STATE_PRESSED)) {
        lv_draw_rect_dsc_t background; lv_draw_rect_dsc_init(&background);
        background.bg_color = lv_color_hex(0x353436);
        lv_draw_rect(context, &background, &area);
    }
    lv_area_t line = area; line.y2 = line.y1 + (active ? 1 : 0);
    lv_draw_rect_dsc_t indicator; lv_draw_rect_dsc_init(&indicator);
    indicator.bg_color = lv_color_hex(active ? interface_accent : PANEL_LINE);
    lv_draw_rect(context, &indicator, &line);
    lv_area_t icon = {area.x1 + (lv_area_get_width(&area) - 24) / 2, area.y1 + 6, 0, area.y1 + 29};
    icon.x2 = icon.x1 + 23;
    lv_draw_img_dsc_t image; lv_draw_img_dsc_init(&image);
    image.recolor = lv_color_hex(active ? panel_accent_label(interface_accent,PANEL_SURFACE) : PANEL_MUTED); image.recolor_opa = LV_OPA_COVER;
    lv_draw_img(context, &image, &icon, navigation_icons[index]);
    lv_draw_label_dsc_t label; lv_draw_label_dsc_init(&label);
    label.font = panel_font(14); label.color = lv_color_hex(active ? PANEL_TEXT : PANEL_MUTED);
    label.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t caption = area; caption.y1 = area.y2 - 18;
    lv_draw_label(context, &label, &caption, panel_translate(navigation_labels[index]), NULL);
}

static void draw_navigation(lv_obj_t *screen)
{
    navigation.bar = lv_obj_create(screen);
    lv_obj_remove_style_all(navigation.bar);
    lv_obj_set_size(navigation.bar, 480, 60);
    lv_obj_set_pos(navigation.bar, 0, 420);
    lv_obj_clear_flag(navigation.bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(navigation.bar, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(navigation.bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(navigation.bar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(navigation.bar, lv_color_hex(PANEL_LINE), 0);
    lv_obj_set_style_border_width(navigation.bar, 0, 0);
    for (unsigned i = 0; i < NAV_COUNT; ++i) {
        lv_obj_t *button = lv_btn_create(navigation.bar);
        lv_obj_remove_style_all(button);
        lv_obj_set_size(button, 96, 60);
        navigation.buttons[i] = button;
        lv_obj_add_event_cb(button, draw_navigation_button, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)i);
        lv_obj_add_event_cb(button, navigate_operator, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
    }
    devices.open = navigation.buttons[NAV_DEVICES];
    colour_button = navigation.buttons[NAV_COLOUR];
    lv_timer_create(navigation_tick, 20, NULL);
    sync_navigation();
}

static void draw_setup_action_icon(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    const lv_img_dsc_t *icon = lv_event_get_user_data(event);
    lv_area_t area;
    lv_obj_get_coords(button, &area);
    area.x1 += 14;
    area.y1 += (lv_obj_get_height(button) - icon->header.h) / 2;
    area.x2 = area.x1 + icon->header.w - 1;
    area.y2 = area.y1 + icon->header.h - 1;
    lv_draw_img_dsc_t drawing;
    lv_draw_img_dsc_init(&drawing);
    lv_obj_init_draw_img_dsc(button, LV_PART_MAIN, &drawing);
    drawing.recolor = lv_color_hex(PANEL_MUTED);
    drawing.recolor_opa = LV_OPA_COVER;
    lv_draw_img(lv_event_get_draw_ctx(event), &drawing, &area, icon);
}

static lv_obj_t *setup_action_button(lv_obj_t *parent, const char *title,
                                    const lv_img_dsc_t *icon, lv_coord_t width)
{
    lv_obj_t *button = panel_button(parent, width, 44);
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(SETUP_BUTTON), 0);
    lv_obj_set_style_border_opa(button, LV_OPA_60, 0);
    lv_obj_set_style_border_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_t *caption = lv_label_create(button);
    lv_label_set_text_static(caption, title);
    lv_obj_align(caption, LV_ALIGN_LEFT_MID, 40, 0);
    lv_obj_add_event_cb(button, draw_setup_action_icon, LV_EVENT_DRAW_MAIN, (void *)icon);
    return button;
}

static lv_area_t setup_network_area(lv_obj_t *surface)
{
    lv_area_t area;
    lv_obj_get_coords(surface, &area);
    return (lv_area_t){area.x1 + 28, area.y1 + 353, area.x1 + 451,
                       area.y1 + 353 + lv_font_get_line_height(panel_font(12)) - 1};
}

static void draw_brand_backdrop(lv_event_t *event)
{
    /* Static solid facets reuse the current draw buffer; no image or idle timer. */
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target(event), &area);
    lv_draw_rect_dsc_t facet;
    lv_draw_rect_dsc_init(&facet);
    facet.bg_color = lv_color_hex(0x202022);
    const lv_point_t left[] = {{area.x1, area.y1}, {area.x1 + 148, area.y1},
                               {area.x1, area.y1 + 237}};
    lv_draw_polygon(lv_event_get_draw_ctx(event), &facet, left, 3);
    const lv_point_t right[] = {{area.x2, area.y1 + 220}, {area.x2, area.y2},
                                {area.x1 + 317, area.y2}};
    lv_draw_polygon(lv_event_get_draw_ctx(event), &facet, right, 3);
}

static void draw_setup_backdrop(lv_event_t *event)
{
    draw_brand_backdrop(event);
    if (setup.network[0]) {
        lv_draw_label_dsc_t text;
        lv_draw_label_dsc_init(&text);
        text.font = panel_font(12);
        text.color = lv_color_hex(SETUP_NETWORK);
        text.align = LV_TEXT_ALIGN_CENTER;
        const lv_area_t network = setup_network_area(lv_event_get_target(event));
        lv_draw_label(lv_event_get_draw_ctx(event), &text, &network, setup.network, NULL);
    }
}

static void draw_setup(lv_obj_t *screen)
{
    setup.surface = lv_obj_create(screen);
    lv_obj_remove_style_all(setup.surface);
    lv_obj_set_size(setup.surface, 480, 480);
    lv_obj_clear_flag(setup.surface, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    /* The preview's #171617 truncates to green-biased (16,20,16) in RGB565.
       This neighbouring neutral encodes without that visible channel bias. */
    lv_obj_set_style_bg_color(setup.surface, lv_color_hex(0x181818), 0);
    lv_obj_set_style_bg_opa(setup.surface, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(setup.surface, draw_setup_backdrop, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_align(panel_image(setup.surface, &art_advatek_setup_logo, PANEL_TEXT), LV_ALIGN_TOP_MID, 0, 35);

    lv_obj_t *heading = lv_label_create(setup.surface);
    lv_label_set_text_static(heading, "DEVICE SETUP");
    lv_obj_set_style_text_color(heading, lv_color_hex(SETUP_LABEL), 0);
    lv_obj_set_style_text_font(heading, panel_font(12), 0);
    lv_obj_set_style_text_letter_space(heading, 2, 0);
    lv_obj_align(heading, LV_ALIGN_TOP_MID, 0, 154);

    setup.connect = lv_label_create(setup.surface);
    lv_label_set_text_static(setup.connect, "Connect to");
    lv_obj_set_style_text_color(setup.connect, lv_color_hex(SETUP_LABEL), 0);
    lv_obj_align(setup.connect, LV_ALIGN_TOP_MID, 0, 189);

    setup.address = lv_label_create(setup.surface);
    lv_obj_set_style_text_font(setup.address, panel_font(26), 0);
    lv_label_set_long_mode(setup.address, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_max_width(setup.address, 420, 0);
    lv_obj_set_style_bg_color(setup.address, lv_color_hex(SETUP_ADDRESS), 0);
    lv_obj_set_style_bg_opa(setup.address, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(setup.address, 9, 0);
    lv_obj_set_style_pad_all(setup.address, 12, 0);
    lv_obj_set_style_pad_hor(setup.address, 18, 0);
    lv_obj_set_style_border_width(setup.address, 1, 0);
    lv_obj_set_style_border_color(setup.address, lv_color_hex(interface_accent), 0);
    lv_obj_set_style_border_side(setup.address, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_align(setup.address, LV_ALIGN_TOP_MID, 0, 221);

    setup.message = lv_label_create(setup.surface);
    lv_obj_set_width(setup.message, 424);
    lv_obj_set_style_text_align(setup.message, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(setup.message, lv_color_hex(SETUP_MESSAGE), 0);
    lv_obj_set_style_text_font(setup.message, panel_font(18), 0);
    lv_obj_set_style_text_line_space(setup.message, 6, 0);
    lv_obj_align(setup.message, LV_ALIGN_TOP_MID, 0, 238);

}

static void draw_panel(void)
{
    lv_disp_t *display = lv_disp_get_default();
    panel_profile_snapshot(&cue_ui->profile);
    panel_language_apply(cue_ui->profile.language);
    interface_accent=panel_profile_accent(&cue_ui->profile);
    set_panel_theme(display);
    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_set_style_text_color(screen, lv_color_hex(PANEL_TEXT), 0);
    lv_obj_set_style_text_font(screen, panel_font(16), 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    operator_surface = lv_obj_create(screen);
    lv_obj_remove_style_all(operator_surface);
    lv_obj_set_size(operator_surface, 480, 480);
    lv_obj_clear_flag(operator_surface, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    draw_cue_logo(operator_surface);

    touch_present = false;
    for (lv_indev_t *input = lv_indev_get_next(NULL); input != NULL; input = lv_indev_get_next(input)) {
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER) {
            touch_present = true;
            break;
        }
    }

    lv_obj_t *status = lv_label_create(operator_surface);
    lv_obj_set_width(status, 448);
    lv_label_set_text_static(status, idle_cue_status());
    lv_obj_align(status, LV_ALIGN_TOP_LEFT, 16, 404);
    lv_obj_set_style_text_font(status, panel_font(14), 0);
    lv_label_set_long_mode(status, LV_LABEL_LONG_DOT);
    lv_obj_set_height(status, 16);
    cue_ui->status = status;
    lv_obj_t **lights_labels[] = {&cue_ui->lights_status, &cue_ui->lights_missing};
    for (size_t i = 0; i < sizeof(lights_labels) / sizeof(lights_labels[0]); ++i) {
        lv_obj_t *label = *lights_labels[i] = lv_label_create(operator_surface);
        lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
        lv_obj_set_size(label, 400, 18);
        lv_obj_set_style_text_font(label, panel_font(14), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(PANEL_MUTED), 0);
        lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 324 + (lv_coord_t)(18 * i));
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    }
    ESP_LOGI(TAG, "Pointer input registered: %s", touch_present ? "yes" : "no");

    ethernet_label = lv_label_create(operator_surface);
    lv_obj_set_size(ethernet_label, 168, 30);
    lv_label_set_long_mode(ethernet_label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(ethernet_label, panel_font(12), 0);
    lv_obj_set_style_text_color(ethernet_label, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_align(ethernet_label, LV_ALIGN_TOP_LEFT, 16, 441);
    panel_profile_snapshot(&cue_ui->profile);
    cue_ui->media_generation = profile_auth_generation();
    cue_ui->index = cue_ui->profile.home_page;
    cue_ui->name = lv_label_create(operator_surface);
    lv_obj_set_style_text_font(cue_ui->name, panel_font(20), 0);
    lv_label_set_long_mode(cue_ui->name, LV_LABEL_LONG_DOT);
    lv_obj_set_size(cue_ui->name, 448, lv_font_get_line_height(panel_font(20)));
    lv_obj_align(cue_ui->name, LV_ALIGN_TOP_LEFT, 16, 62);
    cue_ui->previous = page_button(operator_surface, LV_ALIGN_TOP_LEFT, &art_chevron_left);
    cue_ui->next = page_button(operator_surface, LV_ALIGN_TOP_RIGHT, &art_chevron_right);
    cue_ui->grid = lv_obj_create(operator_surface);
    lv_obj_remove_style_all(cue_ui->grid);
    lv_obj_clear_flag(cue_ui->grid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(cue_ui->grid, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(cue_ui->grid, cue_swipe, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(cue_ui->grid, cue_swipe, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(cue_ui->grid, cue_swipe, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(cue_ui->grid, cue_swipe, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_set_height(cue_ui->grid, 248);
    cue_ui->dots = lv_obj_create(operator_surface);
    lv_obj_remove_style_all(cue_ui->dots);
    lv_obj_clear_flag(cue_ui->dots, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(cue_ui->dots, 400, 44);
    lv_obj_align(cue_ui->dots, LV_ALIGN_TOP_MID, 0, 359);
    lv_obj_move_foreground(cue_ui->previous);
    lv_obj_move_foreground(cue_ui->next);
    render_cue_page();

    draw_setup(screen);
    draw_more(screen);
    setup.settings = setup_action_button(setup.surface, "Admin settings", &art_cog_small, 216);
    lv_obj_align(setup.settings, LV_ALIGN_BOTTOM_LEFT, 16, -12);
    lv_obj_add_event_cb(setup.settings, open_admin, LV_EVENT_CLICKED, NULL);
    setup.discover = menu_button(setup.surface, "Find PixLites", 448, 44);
    lv_obj_align(setup.discover, LV_ALIGN_BOTTOM_MID, 0, -62);
    panel_primary(setup.discover);
    lv_obj_add_event_cb(setup.discover, open_admin, LV_EVENT_SHORT_CLICKED, NULL);
    lv_timer_t *ethernet_timer = lv_timer_create(update_ethernet_status, 500, ethernet_label);
    ESP_ERROR_CHECK(ethernet_timer != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    update_ethernet_status(ethernet_timer);

    lv_obj_t *access = setup_action_button(setup.surface, "Web access code", &art_lock, 216);
    lv_obj_align(access, LV_ALIGN_BOTTOM_RIGHT, -16, -12);
    code_label = lv_obj_get_child(access, 0);
    lv_obj_add_event_cb(access, show_code, LV_EVENT_CLICKED, code_label);

    draw_admin(screen);
    draw_devices(screen);
    draw_media(screen);
    draw_cue_confirmation(screen);
    draw_operator_lock(screen);
    wake_screen = lv_obj_create(screen);
    lv_obj_remove_style_all(wake_screen);
    lv_obj_set_size(wake_screen, 480, 480);
    lv_obj_clear_flag(wake_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(wake_screen, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(wake_screen, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(wake_screen, wake_pressed, LV_EVENT_PRESSED, NULL);
#ifdef ESP_PLATFORM
    lv_obj_set_style_bg_color(wake_screen, lv_color_black(), 0);
    wake_art = lv_img_create(wake_screen);
    lv_obj_clear_flag(wake_art, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(wake_art, LV_ALIGN_CENTER, 0, 0);
#else
    lv_obj_set_style_bg_color(wake_screen, lv_color_hex(PANEL_BACKGROUND), 0);
    lv_obj_add_event_cb(wake_screen, draw_brand_backdrop, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_align(panel_image(wake_screen, &art_advatek_logo, PANEL_TEXT), LV_ALIGN_CENTER, 0, -29);
    wake_title = lv_label_create(wake_screen);
    lv_label_set_text(wake_title, cue_ui->profile.wake_title);
    lv_obj_set_width(wake_title, 400);
    lv_obj_set_style_text_align(wake_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(wake_title, panel_font(20), 0);
    lv_obj_set_style_text_color(wake_title, lv_color_hex(PANEL_MUTED), 0);
    lv_obj_align(wake_title, LV_ALIGN_CENTER, 0, 26);
#endif
    show_setup(cue_ui->profile.controller_count == 0);
    sync_operator_lock();
    draw_navigation(screen);
    ESP_ERROR_CHECK(lv_timer_create(check_idle, 250, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(lv_timer_create(update_profile, 250, NULL) != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_LOGI(TAG, "Profile revision %lu loaded, brightness %lu%%",
             (unsigned long)cue_ui->profile.revision, (unsigned long)cue_ui->profile.brightness);
}

static void show_first_frame(void *context)
{
    lv_disp_t *display = context;
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(display);
    lv_timer_resume(_lv_disp_get_refr_timer(display));
    const esp_err_t result = board_backlight_set(cue_ui->profile.brightness);
    if (result == ESP_OK) applied_backlight = cue_ui->profile.brightness;
    first_frame_drawn = true;
    if (result == ESP_OK) panel_identify_ready();
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    atomic_store(&first_frame_state, result == ESP_OK && touch_present ? FIRST_FRAME_READY : FIRST_FRAME_FAILED);
    ESP_ERROR_CHECK_WITHOUT_ABORT(result);
#else
    ESP_ERROR_CHECK(result);
#endif
    if (result == ESP_OK) ESP_LOGI(TAG, "Advatek panel frame ready");
}

static void apply_interface_accent(uint32_t accent)
{
    if(interface_accent==accent)return;
    interface_accent=accent;
    const lv_color_t colour=lv_color_hex(accent), ink=lv_color_hex(panel_accent_ink(accent));
    lv_style_set_border_color(&panel_button_pressed,colour);
    lv_style_set_bg_color(&panel_button_primary,colour);
    lv_style_set_border_color(&panel_button_primary,colour);
    lv_style_set_text_color(&panel_button_primary,ink);
    primary_pressed_palette(accent);
    lv_style_set_border_color(&field_focused,colour);
    lv_style_set_bg_color(&accent_cursor,colour);
    lv_style_set_bg_color(&dropdown_selected,colour);
    lv_style_set_text_color(&dropdown_selected,ink);
    set_panel_theme(lv_disp_get_default());
    lv_obj_set_style_bg_color(admin.slider,colour,LV_PART_INDICATOR);
    lv_obj_set_style_border_color(admin.accent,colour,0);
    lv_obj_set_style_border_color(setup.address,colour,0);
    lv_obj_set_style_border_color(media.scenes,colour,LV_STATE_CHECKED);
    lv_obj_set_style_border_color(media.playlists,colour,LV_STATE_CHECKED);
    if(adar_ui.screen){
        lv_obj_set_style_bg_color(adar_ui.toggle,colour,LV_PART_INDICATOR|LV_STATE_CHECKED);
        lv_obj_set_style_border_color(adar_ui.toggle,colour,LV_PART_INDICATOR|LV_STATE_CHECKED);
    }
    lv_obj_report_style_change(NULL);
}

void app_main(void)
{
    lvgl_port_cfg_t config = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_rt_fill_port_cfg(&config);
    ESP_ERROR_CHECK(board_display_start_with_lvgl_cfg(&config));
    ESP_ERROR_CHECK(lvgl_rt_start_hw_tick_1ms());
    ESP_ERROR_CHECK(board_backlight_init());
    if (!cue_ui) cue_ui = panel_memory_allocate(sizeof(*cue_ui));
    if (!admin_snapshot) admin_snapshot = panel_memory_allocate(sizeof(*admin_snapshot));
    if (!refresh_snapshot) refresh_snapshot = panel_memory_allocate(sizeof(*refresh_snapshot));
    ESP_ERROR_CHECK(cue_ui && admin_snapshot && refresh_snapshot ? ESP_OK : ESP_ERR_NO_MEM);
    const esp_err_t reset_result = panel_factory_reset_resume();
    if (reset_result != ESP_OK) {
        ESP_LOGE(TAG, "Factory reset storage requires recovery: %s", esp_err_to_name(reset_result));
        ESP_ERROR_CHECK(lvgl_port_lock(0) ? ESP_OK : ESP_FAIL);
        lv_obj_t *screen = lv_scr_act();
        lv_obj_set_style_bg_color(screen, lv_color_hex(PANEL_BACKGROUND), 0);
        lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
        lv_obj_t *message = lv_label_create(screen);
        lv_obj_set_width(message, 432);
        lv_obj_set_style_text_font(message, panel_font(20), 0);
        lv_obj_set_style_text_color(message, lv_color_hex(PANEL_TEXT), 0);
        lv_label_set_text_static(message, "Panel reset needs recovery\n\nKeep the current firmware.\nSettings could not be reconciled.\nNo network services were started.");
        lv_obj_center(message);
        lv_refr_now(lv_disp_get_default());
        ESP_ERROR_CHECK_WITHOUT_ABORT(board_backlight_set(25));
        lvgl_port_unlock();
        return;
    }
    esp_err_t profile_result = panel_profile_start();
    if (profile_result != ESP_OK) {
        ESP_LOGE(TAG, "Profile storage unavailable: %s", esp_err_to_name(profile_result));
    }
    const esp_err_t logo_result = profile_result == ESP_OK ? panel_logo_start() : ESP_ERR_INVALID_STATE;
#ifdef ESP_PLATFORM
    if (profile_result == ESP_OK && panel_screensaver_start() != ESP_OK)
        ESP_LOGW(TAG, "Screensaver storage unavailable");
#endif
    if (logo_result != ESP_OK) ESP_LOGE(TAG, "Custom logo unavailable: %s", esp_err_to_name(logo_result));
    const esp_err_t services_result = profile_result == ESP_OK ? panel_services_start() : ESP_ERR_INVALID_STATE;
    if (services_result != ESP_OK) ESP_LOGE(TAG, "Network services unavailable: %s", esp_err_to_name(services_result));
    ethernet_start_result = start_wired_ethernet();
#ifdef ADVATEK_WIFI_BENCH
    if (ethernet_start_result == ESP_OK) panel_wifi_bench_start();
#endif
    if (ethernet_start_result != ESP_OK) {
        ESP_LOGE(TAG, "Ethernet start failed: %s", esp_err_to_name(ethernet_start_result));
    }
    esp_err_t auth_result = profile_auth_start();
    if (auth_result != ESP_OK) ESP_LOGE(TAG, "Administrator access unavailable: %s", esp_err_to_name(auth_result));
    if (ethernet_start_result == ESP_OK && auth_result == ESP_OK) start_network();
    if (ethernet_start_result == ESP_OK && services_result == ESP_OK) ESP_ERROR_CHECK_WITHOUT_ABORT(panel_time_start());
#ifdef ADVATEK_ADAR_A4S_COMPATIBILITY
    const esp_err_t adar_policy_result = adar_control_start(true);
#else
    const esp_err_t adar_policy_result = adar_control_start(false);
#endif
    if (adar_policy_result != ESP_OK) ESP_LOGE(TAG, "ADAR policy unavailable: %s", esp_err_to_name(adar_policy_result));
    web_start_result = ethernet_start_result == ESP_OK && auth_result == ESP_OK ? web_preview_start() : ESP_ERR_INVALID_STATE;
    ESP_LOGI(TAG, "Ethernet web preview: %s", esp_err_to_name(web_start_result));
    esp_err_t adar_service_result = ESP_OK;
#if defined(ADVATEK_ADAR_FAMILY) || defined(ADVATEK_ADAR_A4S_COMPATIBILITY)
    if (ethernet_start_result == ESP_OK) {
        const adar_panel_identity_t identity = {
#ifdef ADVATEK_ADAR_A4S_COMPATIBILITY
            .family = ADAR_PIXLITE_MK3_FAMILY, .oem = 0, .firmware_check_bit = 0, .a4s_compatibility = true,
#else
            .family = ADVATEK_ADAR_FAMILY,
            .oem = ADVATEK_ADAR_OEM,
            .firmware_check_bit = ADVATEK_ADAR_FW_CHECK_BIT,
#endif
        };
        adar_service_result = adar_responder_start(&identity, web_start_result == ESP_OK);
        if (adar_service_result != ESP_OK) {
            ESP_LOGE(TAG, "ADAR responder start failed: %s", esp_err_to_name(adar_service_result));
        }
    }
#endif

    (void)adar_service_result;
    ESP_ERROR_CHECK(lvgl_port_lock(0) ? ESP_OK : ESP_FAIL);
    lv_disp_t *display = lv_disp_get_default();
    ESP_ERROR_CHECK(display != NULL && _lv_disp_get_refr_timer(display) != NULL
                    ? ESP_OK : ESP_FAIL);
    draw_panel();
#ifdef ESP_PLATFORM
    panel_osc_start();
    if (!lv_timer_create(poll_osc, 100, NULL)) ESP_LOGW(TAG, "OSC input unavailable");
#endif
    lv_disp_enable_invalidation(display, true);
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    const int64_t frame_deadline = esp_timer_get_time() + FIRST_FRAME_TIMEOUT_US;
#endif
    ESP_ERROR_CHECK(lv_async_call(show_first_frame, display) == LV_RES_OK ? ESP_OK : ESP_FAIL);
    lvgl_port_unlock();
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    while (atomic_load(&first_frame_state) == FIRST_FRAME_WAITING && esp_timer_get_time() < frame_deadline) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    const bool healthy = atomic_load(&first_frame_state) == FIRST_FRAME_READY &&
        esp_timer_get_time() < frame_deadline && profile_result == ESP_OK && auth_result == ESP_OK &&
        ethernet_start_result == ESP_OK && web_start_result == ESP_OK && adar_policy_result == ESP_OK && adar_service_result == ESP_OK;
    if (!healthy) ESP_LOGE(TAG, "Local startup checks failed for OTA health");
    const esp_err_t ota_result = ota_boot_finish(healthy);
    if (ota_result != ESP_OK) ESP_LOGE(TAG, "OTA first-boot decision failed: %s", esp_err_to_name(ota_result));
#endif
}
