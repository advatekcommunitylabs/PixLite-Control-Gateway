#pragma once

#include <stdint.h>

#define INADDR_NONE UINT32_MAX
static inline uint16_t htons(uint16_t value) { return (uint16_t)((value << 8) | (value >> 8)); }
