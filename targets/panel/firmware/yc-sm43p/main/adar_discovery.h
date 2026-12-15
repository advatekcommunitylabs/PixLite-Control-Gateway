#pragma once

#include "cJSON.h"
#include "esp_err.h"
#include "panel_profile.h"

/* Explicit discovery on the operational Ethernet interface. Caller owns the JSON array. */
esp_err_t adar_discover_pixlites(cJSON **devices);

typedef struct {
    size_t count;
    profile_controller_t rows[PROFILE_MAX_CONTROLLERS];
} adar_roster_t;

/* Typed view of the same validated read-only discovery replies. */
esp_err_t adar_discover_roster(adar_roster_t *roster);
