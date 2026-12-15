/* SPDX-License-Identifier: MIT */
#pragma once

#include <stddef.h>
#include <stdint.h>

void pg_sonoff_init();
const char *pg_sonoff_name();
void pg_sonoff_copy_name(char (&out)[32]);
void pg_sonoff_peers_read(char *output, size_t capacity);
bool pg_sonoff_peer(const char *text);
bool pg_lan_set(const char *value);
bool pg_sonoff_set_name(const char *name);
void pg_sonoff_site_time_synced();
void pg_sonoff_network_poll();
unsigned pg_sonoff_assistant_seconds();
bool pg_sonoff_assistant_enable(bool enabled);
bool pg_sonoff_assistant_tags_share(bool enabled);
bool pg_sonoff_assistant_tag_edit(const char *command);
void pg_sonoff_assistant_tags_read(char *output, size_t capacity);
// Called on the Tasmota loop with the three IPv4 values in network byte order.
bool pg_sonoff_apply_assistant_network(uint32_t address, uint32_t mask, uint32_t gateway);
void pg_sonoff_zigbee(uint64_t ieee, const char *model, uint16_t cluster, uint16_t group,
                      uint8_t endpoint, uint8_t command, uint8_t transaction,
                      unsigned payload_length, uint8_t payload_first);
bool pg_sonoff_configure(const char *text, size_t length);
void pg_sonoff_profile_read(char *output, size_t capacity);
bool pg_sonoff_profile_clear();
const char *pg_sonoff_result();
bool pg_sonoff_learn_start(const char *ieee, size_t length);
const char *pg_sonoff_learn_status();
void pg_sonoff_learn_cancel();
bool pg_sonoff_direct_ready();
bool pg_sonoff_browse_start(const char *text, size_t length, bool output = false);
void pg_sonoff_browse_read(unsigned index, char *output, size_t capacity);
