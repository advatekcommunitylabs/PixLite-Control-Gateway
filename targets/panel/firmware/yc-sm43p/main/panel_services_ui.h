#pragma once
#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool (*authorized)(void);
    void (*activity)(void);
    uint32_t (*remaining_ms)(void);
    lv_obj_t *(*button)(lv_obj_t *, const char *, lv_coord_t, lv_coord_t);
    void (*primary)(lv_obj_t *);
    uint32_t background, text;
} panel_services_ui_ops_t;
void panel_services_ui_open(lv_obj_t *parent, unsigned generation, const panel_services_ui_ops_t *ops);
void panel_services_ui_close(void);
bool panel_services_ui_is_open(void);
