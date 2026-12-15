/* SPDX-License-Identifier: MIT */
#pragma once
#include "cJSON.h"
using pg_chunk_fn = bool (*)(void *, const char *);
bool pg_gateway_state(pg_chunk_fn emit, void *context, const char *watch);
int pg_gateway_change(cJSON *request);
bool pg_lan_enabled();
void pg_lan_init();
void pg_lan_poll();
