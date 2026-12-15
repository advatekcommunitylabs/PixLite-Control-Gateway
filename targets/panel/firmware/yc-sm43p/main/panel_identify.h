#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PANEL_IDENTIFY_MS = 8000, PANEL_IDENTIFY_PENDING_MS = 5000 };
/* HTTP only queues a response-gated request. The LVGL task owns rendering.
 * Future ADAR integration must validate its own protocol/authority first. */
void panel_identify_ready(void);
bool panel_identify_available(void);
bool panel_identify_offer(uint32_t token, unsigned generation, uint64_t now_ms);
bool panel_identify_commit(uint32_t token, bool delivered, uint64_t now_ms);
typedef enum { PANEL_IDENTIFY_BUSY, PANEL_IDENTIFY_IDLE, PANEL_IDENTIFY_ACTIVE } panel_identify_phase_t;
panel_identify_phase_t panel_identify_tick(uint64_t now_ms, unsigned generation, uint32_t *elapsed_ms);
void panel_identify_cancel(void);
