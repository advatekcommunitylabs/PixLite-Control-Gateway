/* SPDX-License-Identifier: MIT */
#pragma once
#include "esp_timer.h"
// Simulates SDK callbacks after TLS and frame decoding. The real SDK
// upgrade, certificate checks and TCP behaviour still require a bench run.
#define CONFIG_LOG_MAXIMUM_LEVEL 0
#define CONFIG_WS_TRANSPORT 1
enum { ESP_OK = 0, WS_TRANSPORT_OPCODES_FIN = 128, WS_TRANSPORT_OPCODES_TEXT = 1 };
using ws_transport_opcodes_t = int;
using esp_transport_handle_t = void *;
struct esp_transport_ws_config_t {
    const char *ws_path;
    bool propagate_control_frames;
};
void *handle;
int frames, sends, upgrade, reads;
const char *scenario;
bool is(const char *name) { return !strcmp(name, scenario); }
void *esp_transport_init() { return &handle; }
int esp_transport_set_context_data(void *, void *p)
{
    handle = p;
    return ESP_OK;
}
void *esp_transport_get_context_data(void *) { return handle; }
template <class... Args> int esp_transport_set_func(void *, Args...) { return ESP_OK; }
void *esp_transport_ws_init(void *p) { return p; }
void esp_transport_destroy(void *) {}
int esp_transport_ws_set_config(void *, const esp_transport_ws_config_t *cfg)
{
    return cfg->propagate_control_frames ? 0 : -1;
}
int esp_transport_connect(void *, const char *, int port, int) { return port == 4443 ? 0 : -1; }
int esp_transport_ws_get_upgrade_request_status(void *) { return upgrade; }
int esp_transport_ws_get_read_opcode(void *) { return is("binary") ? 2 : 1; }
bool esp_transport_ws_get_fin_flag(void *) { return !is("fragment"); }
int esp_transport_ws_get_read_payload_len(void *) { return is("too large") ? 9 : 4; }
int esp_transport_ws_send_raw(void *, int opcode, char *body, int size, int)
{
    assert(opcode == 129 && size == 3 && !memcmp(body, "get", 3));
    ++sends;
    body[0] = 'x';
    return is("lost write") ? 0 : size;
}
int esp_transport_read(void *, char *buf, int capacity, int timeout)
{
    assert(timeout > 0 && timeout <= 1500 && capacity >= 2);
    if (is("no reply"))
        return -1;
    if (is("late reply"))
        clock_us += 1500001;
    const char *msg = is("storm") || (is("unsolicited") && !frames) ? "note" : "okay";
    memcpy(buf, msg + (reads % 2) * 2, 2);
    if (++reads % 2 == 0)
        ++frames;
    return 2;
}
