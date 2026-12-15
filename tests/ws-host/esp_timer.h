/* SPDX-License-Identifier: MIT */
#pragma once
#include <cstdint>

inline int64_t clock_us;
inline int64_t esp_timer_get_time() { return clock_us; }
