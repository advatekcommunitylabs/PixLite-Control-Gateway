#pragma once

#include "pixlite_verify.h"

/* Fixed operator guidance only. Never display controller response bodies. */
static inline const char *panel_read_failure(pixlite_verify_result_t result)
{
    switch (result) {
        case PIXLITE_VERIFY_PASSWORD: return "Enable touchscreen credentials in PixLites.";
        case PIXLITE_VERIFY_OPERATOR: return "Enable Operator access on this controller.";
        case PIXLITE_VERIFY_IDENTITY: return "Controller identity mismatch. Reverify in PixLites.";
        case PIXLITE_VERIFY_TRANSPORT: return "Controller connection failed. Verify it in PixLites.";
        case PIXLITE_VERIFY_PROTOCOL: return "Controller response invalid. Verify it in PixLites.";
        case PIXLITE_VERIFY_UNSUPPORTED: return "Controller API unsupported.";
        case PIXLITE_VERIFY_BUSY: return "Controller busy. Refresh when ready.";
        default: return "Read unavailable. Refresh when ready.";
    }
}
