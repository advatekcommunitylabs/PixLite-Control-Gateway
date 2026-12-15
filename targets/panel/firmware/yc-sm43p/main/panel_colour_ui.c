#include "panel_colour_ui.h"
#include "panel_spacing.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board_ethernet_ch390.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "profile_auth.h"
#include "panel_memory.h"
#include "panel_network.h"
#include "panel_display_name.h"
#include "panel_readback.h"
#include "panel_read_failure.h"
#include "panel_caption.h"
#include "panel_i18n.h"
#include "panel_keyboard.h"
#define lv_label_set_text_static panel_label_static
#define lv_label_set_text panel_label_content
#define lv_label_set_text_fmt panel_label_format
#define lv_dropdown_set_options_static panel_dropdown_static


enum { WHEEL_SIZE = 180, WHEEL_RADIUS = 88, COLOUR_READ_US = 10000000, COLOUR_SEND_INTERVAL_US = 120000 };
static struct {
    panel_colour_ui_ops_t ops;
    lv_obj_t *surface, *targets, *refresh, *message, *wheel, *knob, *apply;
    lv_obj_t *sliders[5], *labels[5], *numbers[5], *presets[3];
    lv_obj_t *level, *level_number, *fine_button, *fine, *fine_message, *fine_target, *precision, *value_editor, *value_input, *value_message;
    unsigned editing_channel;
    char fine_caption[128];
    lv_img_dsc_t wheel_image;
    uint8_t *wheel_pixels;
    profile_controller_t controllers[PROFILE_MAX_CONTROLLERS];
    uint8_t white_orders[PROFILE_MAX_CONTROLLERS], cached_channels[PROFILE_MAX_CONTROLLERS];
    size_t count, target;
    uint32_t revision;
    uint32_t preset_colours[3];
    unsigned generation, values[5], bits;
    uint32_t rgb_level;
    unsigned displayed_values[5];
    bool values_drawn;
    profile_cue_colour_t initial;
    bool initial_pending;
    pixlite_colour_layout_t layout, member_layouts[PROFILE_MAX_CONTROLLERS];
    unsigned white_order;
    bool valid, running, link_lost, colour_pending, wheel_drag;
    int64_t next_send;
    const char *connection_notice;
    int64_t sampled_at;
    atomic_uint epoch;
    atomic_bool done;
    struct {
        size_t first, end;
        uint32_t revision;
        unsigned generation, epoch, operator_generation;
        int64_t deadline;
        bool output;
        pixlite_colour_selection_t selection;
    } job;
    pixlite_verify_result_t result;
    pixlite_play_result_t output_result;
    unsigned verified_count;
} colour_ui;

static void hsv_rgb(float h, float s, float v, unsigned maximum, unsigned rgb[3])
{
    float chroma = v * s, segment = h / 60.0f;
    float x = chroma * (1.0f - (float)fabs(fmodf(segment, 2.0f) - 1.0f));
    float r = 0, g = 0, b = 0, m = v - chroma;
    if (segment < 1) { r = chroma; g = x; }
    else if (segment < 2) { r = x; g = chroma; }
    else if (segment < 3) { g = chroma; b = x; }
    else if (segment < 4) { g = x; b = chroma; }
    else if (segment < 5) { r = x; b = chroma; }
    else { r = chroma; b = x; }
    rgb[0] = (unsigned)lroundf((r + m) * maximum);
    rgb[1] = (unsigned)lroundf((g + m) * maximum);
    rgb[2] = (unsigned)lroundf((b + m) * maximum);
}

static void selected_hsv(float *h, float *s, float *v)
{
    const float maximum = panel_colour_max(colour_ui.bits);
    float r = colour_ui.values[0] / maximum, g = colour_ui.values[1] / maximum, b = colour_ui.values[2] / maximum;
    float high = fmaxf(r, fmaxf(g, b)), low = fminf(r, fminf(g, b)), delta = high - low;
    *h = delta == 0 ? 0 : high == r ? 60.0f * fmodf((g - b) / delta, 6.0f) :
        high == g ? 60.0f * ((b - r) / delta + 2.0f) : 60.0f * ((r - g) / delta + 4.0f);
    if (*h < 0) *h += 360;
    *s = high == 0 ? 0 : delta / high;
    *v = high;
}

static void enabled(lv_obj_t *object, bool value)
{
    if (value) lv_obj_clear_state(object, LV_STATE_DISABLED);
    else lv_obj_add_state(object, LV_STATE_DISABLED);
}

static bool all_controllers(void) { return colour_ui.target == colour_ui.count; }

static const char *target_notice(void)
{
    if (!colour_ui.ops.notice) return NULL;
    if (!all_controllers()) return colour_ui.ops.notice(&colour_ui.controllers[colour_ui.target]);
    for (size_t index = 0; index < colour_ui.count; ++index) {
        if (colour_ui.ops.notice(&colour_ui.controllers[index])) return "A controller is unavailable";
    }
    return NULL;
}

static bool previewable(void)
{
    return colour_ui.surface && !colour_ui.ops.busy() && colour_ui.ops.can_act() &&
        colour_ui.revision == panel_profile_revision() && colour_ui.generation == profile_auth_generation();
}

static bool layout_usable(void)
{
    return previewable() && colour_ui.valid && panel_readback_fresh(colour_ui.sampled_at, esp_timer_get_time()) &&
        board_ethernet_ch390_link_up() && !target_notice();
}

static bool ready(void) { return !colour_ui.running && layout_usable(); }

static bool editable(void)
{
    if (colour_ui.ops.selection_only) return previewable();
    return layout_usable() && (!colour_ui.running || colour_ui.job.output);
}

static bool wheel_can_refresh(void)
{
    // Any missing layout can be checked again from the wheel once the target is available.
    return !colour_ui.ops.selection_only && !colour_ui.running &&
        (!colour_ui.valid || !panel_readback_fresh(colour_ui.sampled_at, esp_timer_get_time())) &&
        previewable() && board_ethernet_ch390_link_up() && !target_notice();
}

static void refresh(lv_event_t *event);
static void schedule_colour(void);

static unsigned preview_channels(void)
{
    if (colour_ui.valid) return colour_ui.layout.channels;
    if (!all_controllers() && colour_ui.cached_channels[colour_ui.target]) return colour_ui.cached_channels[colour_ui.target];
    return 3;
}

static void redraw(void)
{
    if (!colour_ui.surface) return;
    const bool usable = ready(), preview = editable();
    const bool assigned = preview_channels() == 5 && colour_ui.white_order != PROFILE_WHITE_UNASSIGNED;
    const bool reversed = colour_ui.white_order == PROFILE_WHITE_COOL_WARM;
    lv_label_set_text_static(colour_ui.labels[3], assigned ? reversed ? "Warm white (X)" : "Warm white (W)" : "White (W)");
    lv_label_set_text_static(colour_ui.labels[4], assigned ? reversed ? "Cold white (W)" : "Cold white (X)" : "Extra (X)");
    if (colour_ui.apply) enabled(colour_ui.apply, usable);
    enabled(colour_ui.wheel, colour_ui.wheel_pixels && (preview || wheel_can_refresh()));
    const bool can_read = !colour_ui.running && !colour_ui.ops.busy();
    enabled(colour_ui.refresh, can_read);
    enabled(colour_ui.targets, can_read);
    enabled(colour_ui.level, preview);
    enabled(colour_ui.fine_button, preview);
    enabled(colour_ui.precision, preview);
    const unsigned maximum = panel_colour_max(colour_ui.bits);
    const unsigned level = panel_rgb_level(colour_ui.rgb_level);
    lv_slider_set_value(colour_ui.level, level, LV_ANIM_OFF);
    lv_label_set_text_fmt(colour_ui.level_number, "%u%%", (level * 100u + 32767) / 65535);
    for (unsigned i = 0; i < 3; ++i) enabled(colour_ui.presets[i], preview);
    for (unsigned i = 0; i < 5; ++i) {
        lv_obj_t *objects[] = {colour_ui.labels[i], colour_ui.sliders[i], colour_ui.numbers[i]};
        for (size_t j = 0; j < sizeof(objects) / sizeof(*objects); ++j) {
            if (i < preview_channels()) lv_obj_clear_flag(objects[j], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(objects[j], LV_OBJ_FLAG_HIDDEN);
        }
        enabled(colour_ui.sliders[i], preview);
        lv_slider_set_range(colour_ui.sliders[i], 0, maximum);
        if (!colour_ui.values_drawn || colour_ui.displayed_values[i] != colour_ui.values[i]) {
            lv_slider_set_value(colour_ui.sliders[i], colour_ui.values[i], LV_ANIM_OFF);
            lv_label_set_text_fmt(colour_ui.numbers[i], "%u", colour_ui.values[i]);
        }
    }
    const bool rgb_changed = !colour_ui.values_drawn ||
        memcmp(colour_ui.displayed_values, colour_ui.values, 3 * sizeof(unsigned)) != 0;
    memcpy(colour_ui.displayed_values, colour_ui.values, sizeof(colour_ui.values));
    colour_ui.values_drawn = true;
    if (!rgb_changed) return;
    float hue, saturation, value;
    selected_hsv(&hue, &saturation, &value);

    const float radians = hue * 0.01745329252f;
    lv_obj_set_pos(colour_ui.knob, WHEEL_SIZE / 2 + (int)lroundf(sinf(radians) * saturation * WHEEL_RADIUS) - 7,
        WHEEL_SIZE / 2 - (int)lroundf(cosf(radians) * saturation * WHEEL_RADIUS) - 7);
    lv_obj_set_style_bg_color(colour_ui.knob, lv_color_make(colour_ui.values[0] * 255u / maximum, colour_ui.values[1] * 255u / maximum, colour_ui.values[2] * 255u / maximum), 0);
}

static void level_changed(lv_event_t *event)
{
    if (!editable()) return;
    const uint32_t value = panel_rgb_level_encode(lv_slider_get_value(lv_event_get_target(event)));
    if (colour_ui.rgb_level == value) return;
    colour_ui.rgb_level = value;
    schedule_colour();
    redraw();
}

static void fine_caption(void)
{
    char target[96];
    if (all_controllers()) snprintf(target, sizeof(target), "%s", panel_translate("All Controllers"));
    else panel_display_name(colour_ui.controllers, colour_ui.count, &colour_ui.controllers[colour_ui.target], target, sizeof(target));
    panel_caption(colour_ui.fine_target, target, 448);
    const char *precision = colour_ui.ops.selection_only ?
        (colour_ui.bits == 16 ? "16-bit preview values (0-65535)" : "8-bit preview values (0-255)") :
        (colour_ui.bits == 16 ? "16-bit values (0-65535)" : "8-bit values (0-255)");
    snprintf(colour_ui.fine_caption, sizeof(colour_ui.fine_caption), "%s\n%s", lv_label_get_text(colour_ui.fine_target), panel_translate(precision));
    lv_label_set_text_static(colour_ui.fine_target, colour_ui.fine_caption);
    lv_obj_set_height(colour_ui.fine_target, 36);
}

static void precision_changed(lv_event_t *event)
{
    if (!editable()) return;
    unsigned bits = lv_dropdown_get_selected(lv_event_get_target(event)) ? 16 : 0;
    if (bits == colour_ui.bits) return;
    const unsigned previous = panel_colour_max(colour_ui.bits), maximum = panel_colour_max(bits);
    for (unsigned i = 0; i < 5; ++i) colour_ui.values[i] = (unsigned)(((uint64_t)colour_ui.values[i] * maximum + previous / 2) / previous);
    colour_ui.bits = bits;
    colour_ui.initial_pending = false;
    colour_ui.values_drawn = false;
    fine_caption();
    redraw();
}

static void finish_value(lv_event_t *event)
{
    if (!colour_ui.value_editor) return;
    if (lv_event_get_code(event) == LV_EVENT_READY && editable()) {
        const char *text = lv_textarea_get_text(colour_ui.value_input);
        char *end; unsigned long value = strtoul(text,&end,10);
        if (!*text || *end || value > panel_colour_max(colour_ui.bits)) {
            lv_label_set_text_static(colour_ui.value_message,colour_ui.bits == 16 ? "16-bit preview values (0-65535)" : "8-bit preview values (0-255)");
            return;
        }
        if (colour_ui.values[colour_ui.editing_channel] != value) {
            colour_ui.values[colour_ui.editing_channel] = (unsigned)value;
            colour_ui.initial_pending = false;
            schedule_colour();
        }
    }
    lv_obj_del(colour_ui.value_editor);colour_ui.value_editor=NULL;colour_ui.value_input=NULL;colour_ui.value_message=NULL;
    redraw();
}

static void edit_value(lv_event_t *event)
{
    if (!editable() || colour_ui.value_editor || lv_obj_has_flag(colour_ui.fine,LV_OBJ_FLAG_HIDDEN)) return;
    colour_ui.editing_channel=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    colour_ui.value_editor=lv_obj_create(colour_ui.fine);
    lv_obj_remove_style_all(colour_ui.value_editor);lv_obj_set_size(colour_ui.value_editor,480,480);
    lv_obj_set_style_bg_color(colour_ui.value_editor,lv_color_hex(colour_ui.ops.background),0);
    lv_obj_set_style_bg_opa(colour_ui.value_editor,LV_OPA_COVER,0);lv_obj_clear_flag(colour_ui.value_editor,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(colour_ui.value_editor,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title=lv_label_create(colour_ui.value_editor);
    lv_label_set_text(title,lv_label_get_text(colour_ui.labels[colour_ui.editing_channel]));lv_obj_set_pos(title,16,16);lv_obj_set_style_text_font(title,panel_font(20),0);
    colour_ui.value_input=lv_textarea_create(colour_ui.value_editor);
    lv_textarea_set_one_line(colour_ui.value_input,true);lv_textarea_set_max_length(colour_ui.value_input,5);
    lv_textarea_set_accepted_chars(colour_ui.value_input,"0123456789");
    char text[6];snprintf(text,sizeof(text),"%u",colour_ui.values[colour_ui.editing_channel]);lv_textarea_set_text(colour_ui.value_input,text);
    lv_obj_set_pos(colour_ui.value_input,16,PANEL_INPUT_TOP);lv_obj_set_size(colour_ui.value_input,448,PANEL_INPUT_HEIGHT);
    colour_ui.value_message=lv_label_create(colour_ui.value_editor);lv_obj_set_pos(colour_ui.value_message,16,154);
    lv_label_set_text_static(colour_ui.value_message,"Preview only");
    lv_obj_t *keyboard=panel_keyboard_create(colour_ui.value_editor,colour_ui.value_input,true);
    lv_obj_add_event_cb(keyboard,finish_value,LV_EVENT_READY,NULL);lv_obj_add_event_cb(keyboard,finish_value,LV_EVENT_CANCEL,NULL);
}

static void fine_changed(lv_event_t *event)
{
    if (!colour_ui.surface) return;
    const bool opening = lv_obj_has_flag(colour_ui.fine, LV_OBJ_FLAG_HIDDEN);
    if (opening) {
        if (!editable()) return;
        fine_caption();
        lv_label_set_text(colour_ui.fine_message, lv_label_get_text(colour_ui.message));
        lv_obj_clear_flag(colour_ui.fine, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(colour_ui.fine);
    } else lv_obj_add_flag(colour_ui.fine, LV_OBJ_FLAG_HIDDEN);
    for (unsigned i = 0; i < 5; ++i) {
        const bool in_fine = opening || i < 3;
        const int x = in_fine ? 16 : 224, y = in_fine ? 92 + 52 * i : 160 + 60 * (i - 3);
        lv_obj_t *owner = in_fine ? colour_ui.fine : colour_ui.surface;
        lv_obj_set_parent(colour_ui.labels[i], owner);
        lv_obj_set_parent(colour_ui.sliders[i], owner);
        lv_obj_set_parent(colour_ui.numbers[i], owner);
        lv_obj_set_pos(colour_ui.labels[i], x, y);
        lv_obj_set_pos(colour_ui.sliders[i], x, y + 24);
        lv_obj_set_width(colour_ui.sliders[i], in_fine ? 448 : 224);
        lv_obj_set_pos(colour_ui.numbers[i], 400, y);
    }
    if (colour_ui.ops.navigation) colour_ui.ops.navigation();
    (void)event;
}

static void wheel_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *input = lv_event_get_indev(event);
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    if (code == LV_EVENT_PRESSED) {
        colour_ui.wheel_drag = editable();
        // This gesture only reads the layout. Even if it completes mid-drag, require a new press to write.
        if (!colour_ui.wheel_drag && wheel_can_refresh()) refresh(NULL);
    }
    if (!colour_ui.wheel_drag || !editable()) {
        colour_ui.wheel_drag = false;
        return;
    }
    colour_ui.initial_pending = false;
    lv_point_t point; lv_area_t area;
    lv_indev_get_point(input, &point);
    lv_obj_get_coords(colour_ui.wheel, &area);
    float dx = point.x - area.x1 - WHEEL_SIZE / 2, dy = point.y - area.y1 - WHEEL_SIZE / 2;
    float saturation = fminf(sqrtf(dx * dx + dy * dy) / WHEEL_RADIUS, 1.0f);
    float hue = atan2f(dx, -dy) * 57.2957795131f;
    if (hue < 0) hue += 360;
    float old_hue, old_saturation, value;
    selected_hsv(&old_hue, &old_saturation, &value);
    unsigned rgb[3];
    hsv_rgb(hue, saturation, value > 0 ? value : 1, panel_colour_max(colour_ui.bits), rgb);
    if (code != LV_EVENT_PRESSED && !memcmp(rgb, colour_ui.values, sizeof(rgb))) return;
    memcpy(colour_ui.values, rgb, sizeof(rgb));
    schedule_colour();
    redraw();
}

static void slider_changed(lv_event_t *event)
{
    if (!editable()) return;
    colour_ui.initial_pending = false;
    const unsigned channel = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    if (channel >= preview_channels()) return;
    const unsigned value = lv_slider_get_value(lv_event_get_target(event));
    if (colour_ui.values[channel] == value) return;
    colour_ui.values[channel] = value;
    schedule_colour();
    redraw();
}

static void preset(lv_event_t *event)
{
    if (!editable()) return;
    colour_ui.initial_pending = false;
    const unsigned index = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    if (index > 2) return;
    unsigned rgb[3];
    for (unsigned i = 0; i < 3; ++i) rgb[i] = ((colour_ui.preset_colours[index] >> (16 - 8 * i)) & 255) * (colour_ui.bits == 16 ? 257 : 1);
    memcpy(colour_ui.values, rgb, sizeof(rgb));
    schedule_colour();
    redraw();
}

static bool read_authorized(void *context)
{
    (void)context;
    return atomic_load(&colour_ui.epoch) == colour_ui.job.epoch &&
        panel_profile_revision() == colour_ui.job.revision && profile_auth_generation() == colour_ui.job.generation &&
        (!colour_ui.job.output || (!panel_demo_enabled() &&
            profile_operator_policy().generation == colour_ui.job.operator_generation)) &&
        board_ethernet_ch390_link_up() && esp_timer_get_time() < colour_ui.job.deadline;
}

static void read_worker(void *context)
{
    (void)context;
    const pixlite_native_authority_t authority = {.revision = colour_ui.job.revision, .generation = colour_ui.job.generation,
        .authorized = read_authorized};
    colour_ui.result = PIXLITE_VERIFY_UNAVAILABLE;
    for (size_t index = colour_ui.job.first; index < colour_ui.job.end && read_authorized(NULL); ++index) {
        colour_ui.result = pixlite_read_native_colour_layout(&colour_ui.controllers[index], &authority,
            &colour_ui.member_layouts[index]);
        if (colour_ui.result != PIXLITE_VERIFY_OK) break;
    }
    atomic_store(&colour_ui.done, true);
    vTaskDelete(NULL);
}

static void refresh(lv_event_t *event)
{
    (void)event;
    if (!colour_ui.surface || colour_ui.running || colour_ui.ops.busy() || !colour_ui.ops.can_act() ||
        colour_ui.revision != panel_profile_revision() || colour_ui.generation != profile_auth_generation()) return;
    colour_ui.valid = false;
    colour_ui.colour_pending = false;
    colour_ui.wheel_drag = false;
    colour_ui.job.output = false;
    colour_ui.job.first = all_controllers() ? 0 : colour_ui.target;
    colour_ui.job.end = all_controllers() ? colour_ui.count : colour_ui.target + 1;
    colour_ui.job.revision = colour_ui.revision;
    colour_ui.job.generation = colour_ui.generation;
    atomic_fetch_add(&colour_ui.epoch, 1);
    colour_ui.job.epoch = atomic_load(&colour_ui.epoch);
    colour_ui.job.deadline = esp_timer_get_time() + COLOUR_READ_US;
    colour_ui.running = true;
    atomic_store(&colour_ui.done, false);
    lv_label_set_text_static(colour_ui.message, "Reading pixel layout");
    if (xTaskCreate(read_worker, "panel-colour-read", 12288, NULL, 2, NULL) != pdPASS) {
        colour_ui.running = false;
        lv_label_set_text_static(colour_ui.message, "Could not start controller read");
    }
    redraw();
}

static void target_changed(lv_event_t *event)
{
    (void)event;
    if (!colour_ui.surface || colour_ui.running || colour_ui.ops.busy()) return;
    const size_t target = lv_dropdown_get_selected(colour_ui.targets);
    if (target > colour_ui.count || (target == colour_ui.count && (colour_ui.ops.selection_only || colour_ui.count < 2))) return;
    colour_ui.target = target;
    colour_ui.connection_notice = NULL;
    colour_ui.valid = false;
    colour_ui.initial_pending = false;
    colour_ui.values[3] = colour_ui.values[4] = 0;
    refresh(NULL);
}

static pixlite_colour_selection_t selected_colour(void)
{
    pixlite_colour_selection_t selection = {.layout = colour_ui.layout,
        .colour_16bit = colour_ui.bits == 16, .rgb_level = colour_ui.rgb_level};
    memcpy(selection.values, colour_ui.values, sizeof(selection.values));
    if (selection.layout.channels == 5 && colour_ui.white_order == PROFILE_WHITE_COOL_WARM) {
        selection.values[3] = colour_ui.values[4];
        selection.values[4] = colour_ui.values[3];
    }
    return selection;
}

static void use_colour(lv_event_t *event)
{
    (void)event;
    if (!colour_ui.ops.selection_only || !ready()) return;
    const pixlite_colour_selection_t selection = selected_colour();
    colour_ui.ops.offer(&colour_ui.controllers[colour_ui.target], &selection);
}

/* The selected batch uses a single network lease and rechecks all layouts
 * before its first write. Each member is verified again by the command path. */
static bool output_targets_ready(void)
{
    if (colour_ui.job.end - colour_ui.job.first < 2) return true;
    const pixlite_native_authority_t authority = {.revision = colour_ui.job.revision,
        .generation = colour_ui.job.generation, .authorized = read_authorized};
    for (size_t index = colour_ui.job.first; index < colour_ui.job.end; ++index) {
        pixlite_colour_layout_t layout;
        if (!read_authorized(NULL) ||
            pixlite_read_native_colour_layout(&colour_ui.controllers[index], &authority, &layout) != PIXLITE_VERIFY_OK ||
            !pixlite_colour_layout_matches(&layout, &colour_ui.member_layouts[index])) return false;
    }
    return true;
}

static void output_worker(void *context)
{
    (void)context;
    pixlite_play_request_t request = {.action = PIXLITE_ACTION_COLOUR,
        .authorized = read_authorized};
    colour_ui.output_result = PIXLITE_PLAY_BLOCKED;
    colour_ui.verified_count = 0;
    pixlite_pause_background();
    for (unsigned retry = 0; retry < 200 && pixlite_background_active() && read_authorized(NULL); ++retry)
        vTaskDelay(pdMS_TO_TICKS(10));
    if (read_authorized(NULL) && !pixlite_background_active() && panel_network_reserve()) {
        if (output_targets_ready()) {
            for (size_t index = colour_ui.job.first; index < colour_ui.job.end && read_authorized(NULL); ++index) {
                request.colour = colour_ui.job.selection;
                request.colour.layout = colour_ui.member_layouts[index];
                for (unsigned channel = request.colour.layout.channels; channel < 5; ++channel) request.colour.values[channel] = 0;
                colour_ui.output_result = pixlite_play_native_controller(&colour_ui.controllers[index],
                    colour_ui.job.revision, colour_ui.job.generation, &request);
                if (colour_ui.output_result != PIXLITE_PLAY_VERIFIED) break;
                ++colour_ui.verified_count;
            }
        }
        panel_network_release();
    }
    atomic_store(&colour_ui.done, true);
    vTaskDelete(NULL);
}

static void start_output(void)
{
    if (!ready() || colour_ui.ops.selection_only || panel_demo_enabled()) return;
    colour_ui.colour_pending = false;
    colour_ui.job.first = all_controllers() ? 0 : colour_ui.target;
    colour_ui.job.end = all_controllers() ? colour_ui.count : colour_ui.target + 1;
    colour_ui.job.revision = colour_ui.revision;
    colour_ui.job.generation = colour_ui.generation;
    colour_ui.job.operator_generation = profile_operator_policy().generation;
    colour_ui.job.epoch = atomic_load(&colour_ui.epoch);
    colour_ui.job.deadline = esp_timer_get_time() + COLOUR_READ_US;
    colour_ui.job.output = true;
    colour_ui.job.selection = selected_colour();
    colour_ui.next_send = esp_timer_get_time() + COLOUR_SEND_INTERVAL_US;
    atomic_store(&colour_ui.done, false);
    colour_ui.running = true;
    lv_label_set_text_static(colour_ui.message, "Applying colour...");
    if (xTaskCreate(output_worker, "panel-colour-out", 12288, NULL, 2, NULL) != pdPASS) {
        colour_ui.running = false;
        lv_label_set_text_static(colour_ui.message, "Could not start colour action");
    }
    redraw();
}

static void schedule_colour(void)
{
    if (colour_ui.ops.selection_only || !editable() || panel_demo_enabled()) return;
    colour_ui.colour_pending = true;
    if (!colour_ui.running && esp_timer_get_time() >= colour_ui.next_send) start_output();
}

static void finish_output(void)
{
    const unsigned count = colour_ui.job.end - colour_ui.job.first;
    const char *message = NULL;
    if (colour_ui.verified_count == count && read_authorized(NULL)) {
        colour_ui.sampled_at = colour_ui.job.deadline - COLOUR_READ_US;
        colour_ui.valid = true;
        message = "Colour applied";
    } else {
        colour_ui.valid = colour_ui.colour_pending = false;
        if (count > 1) {
            lv_label_set_text_fmt(colour_ui.message,
                "Colour confirmed on %u of %u. Refresh.", colour_ui.verified_count, count);
            return;
        }
        if (colour_ui.output_result == PIXLITE_PLAY_UNKNOWN || colour_ui.output_result == PIXLITE_PLAY_ACCEPTED)
            message = "Colour could not be confirmed. Refresh.";
        else if (colour_ui.output_result == PIXLITE_PLAY_REJECTED)
            message = "Controller refused colour change";
        else if (colour_ui.output_result == PIXLITE_PLAY_PASSWORD)
            message = "Enable touchscreen credentials in PixLites.";
        else message = "Colour change blocked. Refresh.";
    }
    lv_label_set_text_static(colour_ui.message, message);
    if (count == 1 && colour_ui.ops.report_output)
        colour_ui.ops.report_output(&colour_ui.controllers[colour_ui.job.first], &colour_ui.job.selection, message);
}

static void use_read_layouts(void)
{
    colour_ui.layout = colour_ui.member_layouts[colour_ui.job.first];
    colour_ui.white_order = colour_ui.layout.channels == 5 ? colour_ui.white_orders[colour_ui.job.first] : PROFILE_WHITE_UNASSIGNED;
    for (size_t index = colour_ui.job.first; index < colour_ui.job.end; ++index) {
        const pixlite_colour_layout_t *layout = &colour_ui.member_layouts[index];
        colour_ui.cached_channels[index] = layout->channels;
        if (layout->channels != 5 || colour_ui.white_orders[index] != colour_ui.white_order)
            colour_ui.white_order = PROFILE_WHITE_UNASSIGNED;
        if (layout->channels > colour_ui.layout.channels) colour_ui.layout = *layout;
    }
}

bool panel_colour_ui_is_open(void) { return colour_ui.surface != NULL; }
bool panel_colour_ui_reading(void) { return colour_ui.running; }
bool panel_colour_ui_modal(void)
{
    return colour_ui.surface && (colour_ui.ops.selection_only ||
        !lv_obj_has_flag(colour_ui.fine, LV_OBJ_FLAG_HIDDEN));
}
const char *panel_colour_ui_selected_mac(void) { return colour_ui.surface && !all_controllers() ? colour_ui.controllers[colour_ui.target].mac : NULL; }

void panel_colour_ui_close(void)
{
    if (!colour_ui.surface) return;
    atomic_fetch_add(&colour_ui.epoch, 1);
    if (colour_ui.fine) lv_obj_del(colour_ui.fine);
    colour_ui.fine = NULL;
    colour_ui.value_editor = NULL; colour_ui.value_input = NULL; colour_ui.value_message = NULL;
    lv_obj_del(colour_ui.surface);
    colour_ui.surface = NULL;
    colour_ui.valid = colour_ui.colour_pending = false;
    lv_img_cache_invalidate_src(&colour_ui.wheel_image);
    free(colour_ui.wheel_pixels);
    colour_ui.wheel_pixels = NULL;
    if (colour_ui.ops.navigation) colour_ui.ops.navigation();
}

static void back(lv_event_t *event)
{
    (void)event;
    void (*cancel)(void) = colour_ui.ops.cancel;
    panel_colour_ui_close();
    if (cancel) cancel();
}

void panel_colour_ui_feedback(const char *message)
{
    if (!colour_ui.surface) return;
    lv_label_set_text_static(colour_ui.message, message);
    redraw();
}

void panel_colour_ui_invalidate(void)
{
    colour_ui.valid = colour_ui.colour_pending = false;
    colour_ui.wheel_drag = false;
}

void panel_colour_ui_poll(void)
{
    if (colour_ui.surface && (!colour_ui.ops.can_act() || colour_ui.revision != panel_profile_revision() ||
        colour_ui.generation != profile_auth_generation())) panel_colour_ui_close();
    if (colour_ui.running && atomic_load(&colour_ui.done)) {
        colour_ui.running = false;
        if (colour_ui.surface && atomic_load(&colour_ui.epoch) == colour_ui.job.epoch && colour_ui.job.output) {
            finish_output();
        } else if (colour_ui.surface && atomic_load(&colour_ui.epoch) == colour_ui.job.epoch) {
            colour_ui.valid = read_authorized(NULL) && colour_ui.result == PIXLITE_VERIFY_OK &&
                board_ethernet_ch390_link_up();
            if (colour_ui.valid) {
                colour_ui.sampled_at = colour_ui.job.deadline - COLOUR_READ_US;
                use_read_layouts();
                const bool assigned = colour_ui.white_order != PROFILE_WHITE_UNASSIGNED;
                if (colour_ui.initial_pending) {
                    if (colour_ui.layout.channels == colour_ui.initial.channels &&
                        !strcmp(colour_ui.layout.pixel_type, colour_ui.initial.pixel_type) &&
                        colour_ui.initial.white_mode == (assigned ? PROFILE_COLOUR_WARM_COOL : PROFILE_COLOUR_RAW)) {
                        for (size_t i = 0; i < 5; ++i) colour_ui.values[i] = colour_ui.initial.values[i];
                    } else colour_ui.values[3] = colour_ui.values[4] = 0;
                    colour_ui.initial_pending = false;
                }
                for (unsigned i = colour_ui.layout.channels; i < 5; ++i) colour_ui.values[i] = 0;
                lv_label_set_text_fmt(colour_ui.message, "%s\n%s | %s",
                    all_controllers() ? panel_translate("All Controllers") : colour_ui.layout.pixel_type,
                    colour_ui.layout.channels == 3 ? "RGB" : colour_ui.layout.channels == 4 ? "RGBW" : assigned ? "RGBCCT" : "RGBWX",
                    panel_translate(colour_ui.ops.selection_only ? "Preview only" : "Changes apply live"));
            } else {
                const char *notice = target_notice();
                lv_label_set_text_static(colour_ui.message, notice ? notice : !pixlite_playback_enabled()
                    ? "Controller unavailable" : colour_ui.result == PIXLITE_VERIFY_UNAVAILABLE && !pixlite_clock_ready()
                    ? "Set the panel clock in browser Network." : panel_read_failure(colour_ui.result));
            }
        }
    }
    if (colour_ui.surface && colour_ui.valid && !panel_readback_fresh(colour_ui.sampled_at, esp_timer_get_time())) {
        colour_ui.valid = colour_ui.colour_pending = false;
        colour_ui.wheel_drag = false;
        lv_label_set_text_static(colour_ui.message, colour_ui.ops.selection_only
            ? "Readback expired. Refresh before applying." : "Readback expired. Tap the wheel to refresh.");
    }
    const bool link = board_ethernet_ch390_link_up();
    if (colour_ui.surface && !link && !colour_ui.link_lost) {
        colour_ui.valid = colour_ui.colour_pending = false;
        colour_ui.wheel_drag = false;
        atomic_fetch_add(&colour_ui.epoch, 1);
        colour_ui.link_lost = true;
        lv_label_set_text_static(colour_ui.message, "Ethernet disconnected. Refresh after reconnecting.");
    } else if (colour_ui.surface && link && colour_ui.link_lost) {
        colour_ui.link_lost = false;
        if (!colour_ui.running && !colour_ui.ops.busy())
            lv_label_set_text_static(colour_ui.message, "Refresh before changing output.");
    }
    if (colour_ui.surface) {
        const char *notice = link ? target_notice() : NULL;
        if (!colour_ui.ops.busy() && !colour_ui.running && notice != colour_ui.connection_notice) {
            if (notice) {
                colour_ui.valid = colour_ui.colour_pending = false;
                colour_ui.wheel_drag = false;
                lv_label_set_text_static(colour_ui.message, notice);
            } else if (!colour_ui.valid && !colour_ui.link_lost) {
                lv_label_set_text_static(colour_ui.message, "Refresh before changing output.");
            }
            colour_ui.connection_notice = notice;
        }
        if (colour_ui.colour_pending && !colour_ui.running && esp_timer_get_time() >= colour_ui.next_send) {
            if (ready()) start_output();
            else colour_ui.colour_pending = false;
        }
        if (!lv_obj_has_flag(colour_ui.fine, LV_OBJ_FLAG_HIDDEN) &&
            strcmp(lv_label_get_text(colour_ui.fine_message), lv_label_get_text(colour_ui.message)))
            lv_label_set_text(colour_ui.fine_message, lv_label_get_text(colour_ui.message));
        redraw();
    }
}

static lv_obj_t *colour_slider(lv_obj_t *parent, int x, int y, int width)
{
    lv_obj_t *slider = lv_slider_create(parent);
    lv_slider_set_range(slider, 0, 255);
    lv_obj_set_pos(slider, x, y);
    lv_obj_set_size(slider, width, 18);
    lv_obj_set_ext_click_area(slider, 15);
    lv_obj_set_style_bg_color(slider, lv_color_hex(colour_ui.ops.line), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(colour_ui.ops.accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0xd5d5d7), LV_PART_KNOB);
    return slider;
}

void panel_colour_ui_open(lv_obj_t *parent, const panel_profile_t *profile, const panel_colour_ui_ops_t *ops)
{
    if (colour_ui.surface || colour_ui.running || !ops || !ops->primary || !ops->can_act() || ops->busy() ||
        (!profile->colour_page_enabled && !ops->selection_only) || !profile->controller_count || profile->controller_count > PROFILE_MAX_CONTROLLERS ||
        profile->revision != panel_profile_revision()) return;
    colour_ui.ops = *ops;
    colour_ui.connection_notice = NULL;
    colour_ui.link_lost = false;
    colour_ui.revision = profile->revision;
    colour_ui.generation = profile_auth_generation();
    colour_ui.count = profile->controller_count;
    // Only operator colour offers the group. Cue editing can retain its individual target.
    colour_ui.target = !ops->selection_only && colour_ui.count > 1 ? colour_ui.count : 0;
    memset(colour_ui.cached_channels,0,sizeof(colour_ui.cached_channels));
    for (size_t i = 0; ops->selected_mac && i < profile->controller_count; ++i)
        if (!strcmp(ops->selected_mac, profile->controllers[i].mac)) colour_ui.target = i;
    colour_ui.valid = colour_ui.colour_pending = false;
    colour_ui.white_order = PROFILE_WHITE_UNASSIGNED;
    colour_ui.next_send = 0;
    colour_ui.values_drawn = false;
    memcpy(colour_ui.controllers, profile->controllers, sizeof(colour_ui.controllers));
    memcpy(colour_ui.white_orders, profile->white_orders, sizeof(colour_ui.white_orders));
    colour_ui.values[0] = 241; colour_ui.values[1] = 90; colour_ui.values[2] = 44;
    colour_ui.values[3] = colour_ui.values[4] = 0;
    colour_ui.initial_pending = ops->initial && panel_profile_valid_colour(ops->initial);
    colour_ui.initial = colour_ui.initial_pending ? *ops->initial : (profile_cue_colour_t){0};
    colour_ui.bits = colour_ui.initial.bits;
    colour_ui.rgb_level = colour_ui.initial.rgb_level;
    if (colour_ui.initial_pending) for (size_t i = 0; i < 5; ++i) colour_ui.values[i] = colour_ui.initial.values[i];
    colour_ui.surface = lv_obj_create(parent);
    lv_obj_remove_style_all(colour_ui.surface);
    lv_obj_set_size(colour_ui.surface, 480, 480);
    lv_obj_set_style_bg_color(colour_ui.surface, lv_color_hex(ops->background), 0);
    lv_obj_set_style_bg_opa(colour_ui.surface, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(colour_ui.surface, lv_color_hex(ops->text), 0);
    lv_obj_clear_flag(colour_ui.surface, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(colour_ui.surface, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title = lv_label_create(colour_ui.surface);
    lv_label_set_text_static(title, ops->selection_only ? "Cue colour" : "Colour");
    lv_obj_set_style_text_font(title, panel_font(20), 0);
    lv_obj_set_pos(title, 16, 16);
    colour_ui.refresh = ops->button(colour_ui.surface, "Refresh", PANEL_HEADER_WIDTH, PANEL_HEADER_HEIGHT);
    lv_obj_set_pos(colour_ui.refresh, ops->selection_only ? 260 : 368, 4);
    lv_obj_add_event_cb(colour_ui.refresh, refresh, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_t *exit = ops->button(colour_ui.surface, "Back", 96, 44);
    lv_obj_set_pos(exit, 368, 4);
    lv_obj_add_event_cb(exit, back, LV_EVENT_SHORT_CLICKED, NULL);
    if (!ops->selection_only) lv_obj_add_flag(exit, LV_OBJ_FLAG_HIDDEN);
    colour_ui.targets = lv_dropdown_create(colour_ui.surface);
    char options[PROFILE_MAX_CONTROLLERS * 96 + 64] = {0};
    size_t used = 0;
    for (size_t i = 0; i < colour_ui.count; ++i) {
        char name[96];
        panel_display_name(colour_ui.controllers, colour_ui.count, &colour_ui.controllers[i], name, sizeof(name));
        int bytes = snprintf(options + used, sizeof(options) - used, "%s%s", i ? "\n" : "", name);
        if (bytes < 0 || (size_t)bytes >= sizeof(options) - used) { panel_colour_ui_close(); return; }
        used += (size_t)bytes;
    }
    if (!ops->selection_only && colour_ui.count > 1) {
        const int bytes = snprintf(options + used, sizeof(options) - used, "\n%s", panel_translate("All Controllers"));
        if (bytes < 0 || (size_t)bytes >= sizeof(options) - used) { panel_colour_ui_close(); return; }
    }
    lv_dropdown_set_options(colour_ui.targets, options);
    lv_dropdown_set_selected(colour_ui.targets, colour_ui.target);
    lv_obj_set_pos(colour_ui.targets, 16, 52);
    lv_obj_set_size(colour_ui.targets, 448, 44);
    lv_obj_add_event_cb(colour_ui.targets, target_changed, LV_EVENT_VALUE_CHANGED, NULL);
    colour_ui.wheel = lv_obj_create(colour_ui.surface);
    lv_obj_remove_style_all(colour_ui.wheel);
    lv_obj_set_pos(colour_ui.wheel, 16, 100);
    lv_obj_set_size(colour_ui.wheel, WHEEL_SIZE, WHEEL_SIZE);
    lv_obj_clear_flag(colour_ui.wheel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(colour_ui.wheel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(colour_ui.wheel, wheel_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(colour_ui.wheel, wheel_event, LV_EVENT_PRESSING, NULL);
    memset(&colour_ui.wheel_image, 0, sizeof(colour_ui.wheel_image));
    colour_ui.wheel_image.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    colour_ui.wheel_image.header.w = colour_ui.wheel_image.header.h = WHEEL_SIZE;
    colour_ui.wheel_image.data_size = WHEEL_SIZE * WHEEL_SIZE * LV_IMG_PX_SIZE_ALPHA_BYTE;
    colour_ui.wheel_pixels = panel_memory_allocate(colour_ui.wheel_image.data_size);
    colour_ui.wheel_image.data = colour_ui.wheel_pixels;
    if (colour_ui.wheel_pixels) {
        for (int y = 0; y < WHEEL_SIZE; ++y) for (int x = 0; x < WHEEL_SIZE; ++x) {
            const float dx = x - WHEEL_SIZE / 2, dy = y - WHEEL_SIZE / 2;
            const float distance = sqrtf(dx * dx + dy * dy);
            if (distance > WHEEL_RADIUS) continue;
            float hue = atan2f(dx, -dy) * 57.2957795131f;
            if (hue < 0) hue += 360;
            unsigned rgb[3]; hsv_rgb(hue, distance / WHEEL_RADIUS, 1, 255, rgb);
            lv_img_buf_set_px_color(&colour_ui.wheel_image, x, y, lv_color_make(rgb[0], rgb[1], rgb[2]));
            lv_img_buf_set_px_alpha(&colour_ui.wheel_image, x, y, LV_OPA_COVER);
        }
        lv_obj_t *image = lv_img_create(colour_ui.wheel);
        lv_img_set_src(image, &colour_ui.wheel_image);
        lv_obj_clear_flag(image, LV_OBJ_FLAG_CLICKABLE);
    }
    colour_ui.knob = lv_obj_create(colour_ui.wheel);
    lv_obj_remove_style_all(colour_ui.knob);
    lv_obj_set_size(colour_ui.knob, 14, 14);
    lv_obj_set_style_radius(colour_ui.knob, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(colour_ui.knob, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(colour_ui.knob, 2, 0);
    lv_obj_set_style_border_color(colour_ui.knob, lv_color_white(), 0);
    lv_obj_clear_flag(colour_ui.knob, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    if (!colour_ui.wheel_pixels) lv_obj_add_flag(colour_ui.knob, LV_OBJ_FLAG_HIDDEN);
    for (unsigned i = 0; i < 3; ++i) {
        colour_ui.preset_colours[i] = panel_profile_colour_preset(profile,i);
        colour_ui.presets[i] = ops->button(colour_ui.surface, "", 56, 44);
        lv_obj_set_style_text_font(colour_ui.presets[i], panel_font(14), 0);
        lv_obj_t *swatch=lv_obj_create(colour_ui.presets[i]);lv_obj_remove_style_all(swatch);
        lv_obj_set_size(swatch,28,20);lv_obj_center(swatch);
        lv_obj_set_style_bg_color(swatch,lv_color_hex(colour_ui.preset_colours[i]),0);
        lv_obj_set_style_bg_opa(swatch,LV_OPA_COVER,0);lv_obj_set_style_radius(swatch,4,0);
        lv_obj_set_style_border_width(swatch,1,0);lv_obj_set_style_border_color(swatch,lv_color_hex(ops->line),0);
        lv_obj_clear_flag(swatch,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_pos(colour_ui.presets[i], 16 + 64 * i, 288);
        lv_obj_add_event_cb(colour_ui.presets[i], preset, LV_EVENT_SHORT_CLICKED, (void *)(uintptr_t)i);
    }
    colour_ui.message = lv_label_create(colour_ui.surface);
    lv_obj_set_style_text_font(colour_ui.message, panel_font(14), 0);
    lv_obj_set_pos(colour_ui.message, 16, 336);
    lv_obj_set_style_text_opa(colour_ui.message, LV_OPA_80, 0);
    lv_obj_set_size(colour_ui.message, 448, 32);
    lv_label_set_long_mode(colour_ui.message, LV_LABEL_LONG_WRAP);
    colour_ui.fine = lv_obj_create(parent);
    lv_obj_remove_style_all(colour_ui.fine);
    lv_obj_set_size(colour_ui.fine, 480, 480);
    lv_obj_set_style_bg_color(colour_ui.fine, lv_color_hex(ops->background), 0);
    lv_obj_set_style_bg_opa(colour_ui.fine, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(colour_ui.fine, lv_color_hex(ops->text), 0);
    lv_obj_clear_flag(colour_ui.fine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(colour_ui.fine, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *fine_title = lv_label_create(colour_ui.fine);
    lv_label_set_text_static(fine_title, "Fine tune");
    lv_obj_set_style_text_font(fine_title, panel_font(20), 0);
    lv_obj_set_pos(fine_title, 16, 16);
    lv_obj_t *fine_back = ops->button(colour_ui.fine, "Back", 96, 44);
    panel_header_action(fine_back);
    lv_obj_add_event_cb(fine_back, fine_changed, LV_EVENT_SHORT_CLICKED, NULL);
    colour_ui.precision = lv_dropdown_create(colour_ui.fine);
    lv_dropdown_set_options_static(colour_ui.precision, "8-bit\n16-bit");
    lv_dropdown_set_selected(colour_ui.precision, colour_ui.bits == 16);
    lv_obj_set_pos(colour_ui.precision, 232, 4);
    lv_obj_set_size(colour_ui.precision, 124, 44);
    lv_obj_add_event_cb(colour_ui.precision, precision_changed, LV_EVENT_VALUE_CHANGED, NULL);
    colour_ui.fine_target = lv_label_create(colour_ui.fine);
    lv_label_set_text_static(colour_ui.fine_target, "8-bit preview values (0-255)");
    lv_obj_set_style_text_font(colour_ui.fine_target, panel_font(14), 0);
    lv_obj_set_pos(colour_ui.fine_target, 16, 52);
    colour_ui.fine_message = lv_label_create(colour_ui.fine);
    lv_obj_set_pos(colour_ui.fine_message, 16, 384);
    lv_obj_set_size(colour_ui.fine_message, 448, 64);
    lv_label_set_long_mode(colour_ui.fine_message, LV_LABEL_LONG_WRAP);
    const char *labels[] = {"Red", "Green", "Blue", "White (W)", "Extra (X)"};
    for (unsigned i = 0; i < 5; ++i) {
        lv_obj_t *owner = i < 3 ? colour_ui.fine : colour_ui.surface;
        const int y = i < 3 ? 92 + 72 * i : 160 + 60 * (i - 3);
        colour_ui.labels[i] = lv_label_create(owner);
        lv_label_set_text_static(colour_ui.labels[i], labels[i]);
        lv_obj_set_style_text_font(colour_ui.labels[i], panel_font(16), 0);
        lv_obj_set_pos(colour_ui.labels[i], i < 3 ? 16 : 224, y);
        colour_ui.sliders[i] = colour_slider(owner, i < 3 ? 16 : 224, y + 24, i < 3 ? 448 : 224);
        lv_obj_add_event_cb(colour_ui.sliders[i], slider_changed, LV_EVENT_VALUE_CHANGED, (void *)(uintptr_t)i);
        colour_ui.numbers[i] = lv_label_create(owner);
        lv_obj_set_style_text_font(colour_ui.numbers[i], panel_font(16), 0);
        lv_obj_add_flag(colour_ui.numbers[i],LV_OBJ_FLAG_CLICKABLE);lv_obj_set_ext_click_area(colour_ui.numbers[i],12);
        lv_obj_add_event_cb(colour_ui.numbers[i],edit_value,LV_EVENT_SHORT_CLICKED,(void *)(uintptr_t)i);
        lv_obj_set_size(colour_ui.numbers[i], 64, 20);
        lv_obj_set_style_text_align(colour_ui.numbers[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(colour_ui.numbers[i], 400, y);
    }
    lv_obj_t *level_caption = lv_label_create(colour_ui.surface);
    lv_label_set_text_static(level_caption, "RGB level");
    lv_obj_set_pos(level_caption, 224, 100);
    colour_ui.level_number = lv_label_create(colour_ui.surface);
    lv_obj_set_size(colour_ui.level_number, 48, 20);
    lv_obj_set_style_text_align(colour_ui.level_number, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(colour_ui.level_number, 416, 100);
    colour_ui.level = colour_slider(colour_ui.surface, 224, 124, 224);
    lv_slider_set_range(colour_ui.level, 0, 65535);
    lv_obj_add_event_cb(colour_ui.level, level_changed, LV_EVENT_VALUE_CHANGED, NULL);
    colour_ui.fine_button = ops->button(colour_ui.surface, "Fine tune", 152, 44);
    lv_obj_set_pos(colour_ui.fine_button, 312, 288);
    lv_obj_add_event_cb(colour_ui.fine_button, fine_changed, LV_EVENT_SHORT_CLICKED, NULL);
    colour_ui.apply = NULL;
    if (ops->selection_only) {
        colour_ui.apply = ops->button(colour_ui.surface, "Use colour", 218, 48);
        lv_obj_set_pos(colour_ui.apply, 246, 368);
        ops->primary(colour_ui.apply);
        lv_obj_add_event_cb(colour_ui.apply, use_colour, LV_EVENT_SHORT_CLICKED, NULL);
    }
    refresh(NULL);
    if (ops->navigation) ops->navigation();
}
