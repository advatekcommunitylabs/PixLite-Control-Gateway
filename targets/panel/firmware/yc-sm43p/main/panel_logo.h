#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

enum { PANEL_LOGO_BYTES = 16384, PANEL_LOGO_WIDTH = 240, PANEL_LOGO_HEIGHT = 64,
       PANEL_LOGO_PIXELS = PANEL_LOGO_WIDTH * PANEL_LOGO_HEIGHT * 3 };
bool panel_logo_valid(const uint8_t *record, size_t size);
bool panel_logo_decode(const uint8_t *record, size_t size, uint8_t *pixels, size_t capacity);
uint32_t panel_logo_record_revision(const uint8_t *record);
unsigned panel_logo_width(const uint8_t *record);
unsigned panel_logo_height(const uint8_t *record);
esp_err_t panel_logo_start(void);
esp_err_t panel_logo_version(uint32_t *revision);
esp_err_t panel_logo_read(uint8_t *record, size_t *size);
/* Caller holds authenticated mutation ownership. Header revision is expected. */
esp_err_t panel_logo_save(const uint8_t *record, size_t size);
