#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"

#define SCREENSAVER_SIDE 480
#define SCREENSAVER_BYTES (SCREENSAVER_SIDE * SCREENSAVER_SIDE * 2)

enum { SCREENSAVER_LABS, SCREENSAVER_BLANK, SCREENSAVER_CUSTOM };
enum { SCREENSAVER_KEEP, SCREENSAVER_UPLOAD, SCREENSAVER_REMOVE };

typedef struct {
    uint32_t revision;
    uint8_t mode;
    bool has_image;
} screensaver_state_t;

esp_err_t panel_screensaver_start(void);
screensaver_state_t panel_screensaver_state(void);
uint8_t *panel_screensaver_buffer(void);
esp_err_t panel_screensaver_read(uint32_t revision, uint8_t *pixels);
esp_err_t panel_screensaver_save(uint32_t revision, uint8_t mode, uint8_t operation, const uint8_t *pixels);
