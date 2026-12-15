#pragma once
#include <stdint.h>

/* Zero retains the historical full level. Other values store level + 1. */
static inline unsigned panel_rgb_level(uint32_t encoded)
{ return encoded ? encoded - 1 : 65535; }
static inline uint32_t panel_rgb_level_encode(unsigned level)
{ return level == 65535 ? 0 : level + 1; }
static inline unsigned panel_colour_max(unsigned bits)
{ return bits == 16 ? 65535 : 255; }
static inline unsigned panel_colour_value(unsigned base, unsigned channel, uint32_t level)
{ return channel < 3 ? (unsigned)(((uint64_t)base * panel_rgb_level(level) + 32767) / 65535) : base; }
