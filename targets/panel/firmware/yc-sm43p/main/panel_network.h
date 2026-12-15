#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Volatile demo state. The low bit is enabled, upper bits identify each change.
 * The web writer holds the network lease and controller operation lock. */
unsigned panel_demo_state(void);
void panel_demo_set(bool enabled);
static inline bool panel_demo_enabled(void) { return (panel_demo_state() & 1u) != 0; }

/* IPv4 values use numeric octet order, e.g. 192.0.2.1 is 0xc0000201. */
typedef struct {
    bool automatic;
    uint32_t address;
    uint32_t mask;
    uint32_t gateway;
    uint32_t dns;
} panel_network_settings_t;

typedef enum {
    PANEL_NETWORK_READY,
    PANEL_NETWORK_TRIAL,
    PANEL_NETWORK_RESTORING,
    PANEL_NETWORK_STORAGE_UNKNOWN_RESTORING,
    PANEL_NETWORK_RESTORE_REQUIRED,
    PANEL_NETWORK_STORAGE_UNKNOWN,
    PANEL_NETWORK_STORAGE_UNKNOWN_RESTORE_REQUIRED,
} panel_network_phase_t;

typedef enum {
    PANEL_NETWORK_SAVED,
    PANEL_NETWORK_SAVE_REFUSED,
    PANEL_NETWORK_SAVE_UNKNOWN,
} panel_network_save_t;

typedef struct {
    panel_network_settings_t confirmed;
    panel_network_settings_t trial;
    uint64_t started_ms, restore_started_ms;
    unsigned generation;
    panel_network_phase_t phase;
} panel_network_t;

/* One caller serializes operations. Eligible checks local conflicts and busy
 * operations without traffic. Apply may have partial effects on false.
 * Matches reads back the active interface. Save performs the credential check
 * and starts the durable write before the trial deadline under the same
 * authority boundary. A refused save must
 * prove the previous durable settings are intact; otherwise return UNKNOWN.
 * The clock is monotonic. Storage uncertainty requires durable reconciliation
 * before creating a new state. */
typedef struct {
    void *context;
    uint64_t (*now_ms)(void *context);
    bool (*authorized)(void *context, unsigned generation);
    bool (*eligible)(void *context, const panel_network_settings_t *settings);
    bool (*apply)(void *context, const panel_network_settings_t *settings);
    bool (*matches)(void *context, const panel_network_settings_t *settings);
    panel_network_save_t (*save)(void *context, unsigned generation, uint64_t started_ms,
                                  const panel_network_settings_t *settings);
} panel_network_ops_t;

enum { PANEL_NETWORK_TRIAL_MS = 120000 };

bool panel_network_parse_ipv4(const char *text, uint32_t *address);
bool panel_network_valid_field(unsigned field,uint32_t value);
bool panel_network_valid(const panel_network_settings_t *settings);
bool panel_network_begin(panel_network_t *state, const panel_network_settings_t *settings,
                         unsigned generation, const panel_network_ops_t *ops);
bool panel_network_keep(panel_network_t *state, const panel_network_ops_t *ops);
bool panel_network_restore(panel_network_t *state, const panel_network_ops_t *ops);
void panel_network_poll(panel_network_t *state, const panel_network_ops_t *ops);

/* One lease excludes link reconfiguration from active web mutations. */
bool panel_network_reserve(void);
void panel_network_release(void);

typedef enum {
    PANEL_ETHERNET_IDLE,
    PANEL_ETHERNET_CHANGING,
    PANEL_ETHERNET_TRIAL,
    PANEL_ETHERNET_RESTORE_REQUIRED,
    PANEL_ETHERNET_STORAGE_UNKNOWN,
} panel_ethernet_report_t;

typedef struct {
    unsigned version;
    panel_ethernet_report_t phase;
} panel_ethernet_observation_t;

/* The network owner publishes changes. Readers compare versions across I/O. */
void panel_ethernet_publish(panel_ethernet_report_t phase);
panel_ethernet_observation_t panel_ethernet_observe(void);
