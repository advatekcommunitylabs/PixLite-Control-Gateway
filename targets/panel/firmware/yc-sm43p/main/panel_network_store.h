#pragma once

#include "esp_err.h"
#include "panel_network.h"

/* Missing settings select automatic Ethernet. Errors leave settings untouched. */
esp_err_t panel_network_load(panel_network_settings_t *settings);

/* Called by the network settings owner after live readback, under the same
 * credential and deadline boundary as the trial. The owner serializes access.
 * An uncertain write requires reconciliation with a new read of durable state. */
panel_network_save_t panel_network_store(const panel_network_settings_t *expected,
                                         const panel_network_settings_t *settings);
