#pragma once

#include "esp_err.h"

/* Called only after local authentication, captured confirmation and quiescence.
 * Persists intent only. Settings are cleared on the next boot before services. */
esp_err_t panel_factory_reset_request(void);

/* Must succeed before loading settings or starting Ethernet/authentication.
 * A retained intent resumes the same requested reset after interrupted power. */
esp_err_t panel_factory_reset_resume(void);
