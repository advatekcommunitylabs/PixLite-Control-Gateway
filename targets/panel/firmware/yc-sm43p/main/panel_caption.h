#pragma once

#include <stdio.h>
#include <string.h>
#include "lvgl.h"

/* LVGL DOT wraps at spaces before truncating. With a long unbroken model name
 * that can leave only the MAC prefix. Fit a single line using the actual font,
 * retaining whole UTF-8 code points and an explicit ellipsis. */
static inline void panel_caption(lv_obj_t *label, const char *text, lv_coord_t width)
{
    char caption[96];
    snprintf(caption, sizeof(caption), "%s", text);
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    const lv_coord_t spacing = lv_obj_get_style_text_letter_space(label, LV_PART_MAIN);
    lv_point_t size;
    lv_txt_get_size(&size, caption, font, spacing, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND);
    size_t length = strlen(caption);
    while (size.x > width && length) {
        do { --length; } while (length && (length > sizeof(caption) - 4 ||
            ((unsigned char)caption[length] & 0xc0) == 0x80));
        memcpy(caption + length, "...", 4);
        lv_txt_get_size(&size, caption, font, spacing, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND);
    }
    lv_obj_set_size(label, width, 20);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_label_set_text(label, caption);
}
