#pragma once

#include <stdbool.h>
#include <stdint.h>

/* A sample is bounded from the start of its read, never from a later repaint.
 * Reject reversed clocks as well as the exact expiry boundary. */
static inline bool panel_readback_fresh(int64_t sampled_at, int64_t now)
{
    return sampled_at >= 0 && now >= sampled_at && now - sampled_at < 30000000;
}
