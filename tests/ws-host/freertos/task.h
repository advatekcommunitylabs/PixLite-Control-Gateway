/* SPDX-License-Identifier: MIT */
#pragma once
#include "esp_timer.h"
inline void vTaskDelay(int) { clock_us += 1000; }
