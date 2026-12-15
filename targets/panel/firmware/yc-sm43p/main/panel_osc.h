#pragma once

#include "panel_profile.h"

// Retain the on-flash record width. Only PG_CUE_LIMIT entries can be armed.
enum { PANEL_OSC_MAX_CUES = PROFILE_MAX_PAGES * PROFILE_MAX_CUES };

typedef struct {
    uint32_t sender;
    uint16_t port, count;
    char cue_ids[PANEL_OSC_MAX_CUES][PROFILE_CUE_ID_BYTES];
} panel_osc_config_t;

unsigned panel_osc_cue_number(const uint8_t *data, size_t size);
bool panel_osc_find_cue(const panel_profile_t *profile, const char *id, size_t *page, size_t *index);
void panel_osc_start(void);
void panel_osc_read(panel_osc_config_t *config);
esp_err_t panel_osc_save(uint32_t sender, uint16_t port, const panel_profile_t *profile, bool keep_bindings);
bool panel_osc_receive(const char *ethernet_ip, char id[PROFILE_CUE_ID_BYTES], unsigned *received_generation);
bool panel_osc_generation_matches(unsigned received_generation);
