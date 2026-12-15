#pragma once

#include <stdbool.h>
#include "lvgl.h"

/* Fixed 480px panel: 16px edges and a 12px gap between paired actions. */
enum { PANEL_EDGE = 16, PANEL_ACTION_GAP = 12,
       PANEL_ACTION_WIDTH = (480 - 2 * PANEL_EDGE - PANEL_ACTION_GAP) / 2,
       PANEL_ACTION_HEIGHT = 48, PANEL_HEADER_WIDTH = 96, PANEL_HEADER_HEIGHT = 44 };

static inline void panel_header_action(lv_obj_t *button)
{
    lv_obj_set_size(button, PANEL_HEADER_WIDTH, PANEL_HEADER_HEIGHT);
    lv_obj_align(button, LV_ALIGN_TOP_RIGHT, -PANEL_EDGE, 4);
}

static inline void panel_footer_action(lv_obj_t *button, bool primary)
{
    lv_obj_set_size(button, PANEL_ACTION_WIDTH, PANEL_ACTION_HEIGHT);
    lv_obj_align(button, primary ? LV_ALIGN_BOTTOM_RIGHT : LV_ALIGN_BOTTOM_LEFT,
                 primary ? -PANEL_EDGE : PANEL_EDGE, -PANEL_EDGE);
}
