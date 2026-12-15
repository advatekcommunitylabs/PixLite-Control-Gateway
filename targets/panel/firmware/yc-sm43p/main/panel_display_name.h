#pragma once

#include <stdio.h>
#include <string.h>
#include "panel_profile.h"

/* Presentation only. Requests and saved bindings continue to use the full MAC. */
static inline void panel_display_name(const profile_controller_t *roster, size_t count,
    const profile_controller_t *controller, char *output, size_t capacity)
{
    if (!output || !capacity) return;
    output[0] = 0;
    if (!controller) return;
    bool duplicate = false;
    for (size_t i = 0; i < count; ++i)
        if (strcmp(roster[i].mac, controller->mac) && !strcmp(roster[i].model, controller->model)) duplicate = true;
    if (!duplicate) { snprintf(output, capacity, "%s", controller->model); return; }
    unsigned suffix = 4;
    for (; suffix < 12; suffix += 2) {
        bool unique = true;
        for (size_t i = 0; i < count; ++i)
            if (strcmp(roster[i].mac, controller->mac) && !strcmp(roster[i].model, controller->model) &&
                !strcmp(roster[i].mac + 12 - suffix, controller->mac + 12 - suffix)) unique = false;
        if (unique) break;
    }
    /* Keep the distinguishing suffix visible even when the name is ellipsized. */
    snprintf(output, capacity, "[%s] %s", controller->mac + 12 - suffix, controller->model);
}
