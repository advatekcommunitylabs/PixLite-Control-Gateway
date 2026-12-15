/* SPDX-License-Identifier: MIT */
#pragma once

#include "cJSON.h"

void pg_sonoff_adar_init();
void pg_sonoff_adar_poll();
unsigned pg_sonoff_assistant_seconds();
bool pg_sonoff_assistant_enable(bool enabled);
// Caller owns the bounded roster. A null result means discovery could not run.
cJSON *pg_sonoff_discover();
