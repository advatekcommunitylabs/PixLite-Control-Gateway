#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

enum { PANEL_NTP_SERVER_BYTES = 64, PANEL_SERVICES_RECORD_BYTES = 80 };
typedef struct {
    uint32_t revision;
    bool http, ntp_enabled;
    char ntp_server[PANEL_NTP_SERVER_BYTES];
} panel_services_t;

void panel_services_defaults(panel_services_t *settings);
bool panel_services_valid(const panel_services_t *settings);
bool panel_services_encode(const panel_services_t *settings, uint8_t record[PANEL_SERVICES_RECORD_BYTES]);
bool panel_services_decode(const uint8_t *record, size_t size, panel_services_t *settings);
esp_err_t panel_services_start(void);
bool panel_services_read(panel_services_t *settings);
bool panel_services_available(void);
bool panel_services_http(void);
/* Caller must hold the administrator generation through profile_auth_apply. */
esp_err_t panel_services_save(const panel_services_t *settings);

/* The NTP task never runs on the LVGL or HTTP task. Disabled by default. */
esp_err_t panel_time_start(void);
const char *panel_time_status(void);
