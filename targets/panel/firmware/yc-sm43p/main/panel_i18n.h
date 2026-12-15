#pragma once
#include "lvgl.h"
#include <stddef.h>
const char *panel_translate(const char *source);
void panel_language_apply(unsigned language);
unsigned panel_language_current(void);
void panel_label_static(lv_obj_t *label,const char *source);
void panel_label_content(lv_obj_t *label,const char *content);
void panel_label_format(lv_obj_t *label,const char *format,...) __attribute__((format(printf,2,3)));
void panel_dropdown_static(lv_obj_t *object,const char *options);
const lv_font_t *panel_font(unsigned size);
size_t panel_language_bindings(void);
unsigned panel_language_overflows(void);
