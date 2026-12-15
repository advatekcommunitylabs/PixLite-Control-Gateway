#pragma once
#include "adar_control.h"
esp_err_t adar_policy_load(adar_policy_t *policy);
esp_err_t adar_policy_store(const adar_policy_t *expected, const adar_policy_t *policy, bool *uncertain);
