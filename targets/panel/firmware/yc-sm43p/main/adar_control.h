#pragma once
#include "esp_err.h"
#include "panel_network.h"

typedef struct { bool enabled; char name[33]; uint32_t epoch; } adar_policy_t;
typedef struct {
    panel_network_settings_t settings;
    unsigned generation;
    uint32_t revision, epoch, ticket;
    uint64_t offered_ms;
} adar_command_t;

/* Discovery compatibility is separate from controller discovery and profile
 * data. The native network owner alone consumes and performs IP changes. */
esp_err_t adar_control_start(bool supported);
bool adar_control_supported(void);
bool adar_policy_valid(const adar_policy_t *policy);
bool adar_policy_read(adar_policy_t *policy);
esp_err_t adar_policy_update(unsigned generation, uint32_t epoch, const adar_policy_t *policy);
bool adar_control_offer(const panel_network_settings_t *settings, unsigned generation,
                        uint32_t revision, uint64_t now_ms, uint32_t *ticket);
bool adar_control_take(uint64_t now_ms, adar_command_t *command);
bool adar_control_authorized(uint32_t ticket);
bool adar_control_finish(uint32_t ticket, uint16_t result);
bool adar_control_release(uint32_t ticket);
bool adar_control_result(uint32_t ticket, uint16_t *result);
