/* SPDX-License-Identifier: MIT */
#pragma once
#include <stddef.h>

using nvs_handle_t = int;
enum { ESP_OK, NVS_READWRITE, ESP_ERR_NVS_NOT_ENOUGH_SPACE, NVS_ERROR };
int nvs_open(const char *, int, nvs_handle_t *);
int nvs_commit(nvs_handle_t);
int nvs_get_blob(nvs_handle_t, const char *, void *, size_t *);
int nvs_set_blob(nvs_handle_t, const char *, const void *, size_t);
void nvs_close(nvs_handle_t);
