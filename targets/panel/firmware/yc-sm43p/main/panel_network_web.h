#pragma once
#include "panel_network.h"

enum { PANEL_NETWORK_WEB_TOKEN_BYTES = 33, PANEL_NETWORK_WEB_COMMAND_MS = 5000 };
typedef enum { PANEL_WEB_APPLY, PANEL_WEB_KEEP, PANEL_WEB_RESTORE } panel_network_web_operation_t;
typedef enum {
    PANEL_WEB_NONE, PANEL_WEB_QUEUED, PANEL_WEB_CHANGING, PANEL_WEB_TRIAL,
    PANEL_WEB_KEPT, PANEL_WEB_RESTORED, PANEL_WEB_REFUSED, PANEL_WEB_RECOVERY,
} panel_network_web_phase_t;

typedef struct {
    panel_network_web_operation_t operation;
    unsigned generation;
    uint32_t revision;
    panel_network_settings_t settings;
    char token[PANEL_NETWORK_WEB_TOKEN_BYTES];
} panel_network_web_command_t;

typedef struct {
    panel_network_web_phase_t phase;
    panel_network_web_command_t trial;
    uint32_t remaining_ms;
} panel_network_web_snapshot_t;

/* A bounded mailbox only. The existing native network owner performs all
 * authorization, conflict, lease, trial, readback, save and restoration work. */
void panel_network_web_start(void);
bool panel_network_web_available(void);
bool panel_network_web_offer(const panel_network_web_command_t *command, uint64_t now_ms);
/* The HTTP task calls this after sending its response. Failed/late responses
 * cannot dispatch a command. None of these functions waits for another task. */
bool panel_network_web_commit(const char *token, bool delivered, uint64_t now_ms);
bool panel_network_web_take(uint64_t now_ms, panel_network_web_command_t *command);
bool panel_network_web_publish(const char *token, panel_network_web_phase_t phase, uint64_t started_ms);
bool panel_network_web_read(unsigned generation, uint64_t now_ms, panel_network_web_snapshot_t *snapshot);
