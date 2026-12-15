#pragma once

#include "adar_panel_reply.h"
#include "esp_err.h"

/* Call once after starting Ethernet and the local web service. */
esp_err_t adar_responder_start(const adar_panel_identity_t *identity, bool web_ready);
