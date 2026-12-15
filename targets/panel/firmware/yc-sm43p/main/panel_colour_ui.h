#pragma once

#include "lvgl.h"
#include "panel_profile.h"
#include "pixlite_verify.h"

typedef struct {
    bool (*can_act)(void);
    bool (*busy)(void);
    void (*offer)(const profile_controller_t *, const pixlite_colour_selection_t *); /* Save the cue draft. */
    void (*report_output)(const profile_controller_t *, const pixlite_colour_selection_t *, const char *);
    const char *(*notice)(const profile_controller_t *); /* Observed connection warning, if any. */
    lv_obj_t *(*button)(lv_obj_t *, const char *, lv_coord_t, lv_coord_t);
    void (*primary)(lv_obj_t *); /* Shared visual role; never dispatches an action. */
    uint32_t background, text, accent, line;
    bool selection_only;
    const char *selected_mac;
    const profile_cue_colour_t *initial; /* Copied during open; never retained as mutable input. */
    void (*cancel)(void);
    void (*navigation)(void); /* Refresh the shared operator bar after open/close. */
} panel_colour_ui_ops_t;

void panel_colour_ui_open(lv_obj_t *parent, const panel_profile_t *profile, const panel_colour_ui_ops_t *ops);
void panel_colour_ui_close(void);
void panel_colour_ui_poll(void);
bool panel_colour_ui_is_open(void);
bool panel_colour_ui_reading(void);
void panel_colour_ui_feedback(const char *message);
void panel_colour_ui_invalidate(void);
bool panel_colour_ui_modal(void);
const char *panel_colour_ui_selected_mac(void);
