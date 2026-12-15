/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#define PIXLITE_GATEWAY_DONGLE_M

// SONOFF Dongle-M (ESP32 + MG24). IP101 address 1, external GPIO0 clock.
#undef MODULE
#define MODULE USER_MODULE
#undef ETH_TYPE
#define ETH_TYPE 1
#undef ETH_ADDRESS
#define ETH_ADDRESS 1
#undef ETH_CLKMODE
#define ETH_CLKMODE 0
#define USE_ETHERNET
#define USER_TEMPLATE "{\"NAME\":\"PixLite Gateway MG24\",\"GPIO\":[0,0,0,0,0,5536,0,0,5793,3584,0,5792,0,3552,5600,0,0,0,0,5568,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],\"FLAG\":0,\"BASE\":18}"

#define USE_ZIGBEE
#undef USE_ZIGBEE_ZNP
#define USE_ZIGBEE_EZSP
// Conservative bench default. This does not establish the product RF limit.
#undef USE_ZIGBEE_TXRADIO_DBM
#define USE_ZIGBEE_TXRADIO_DBM 0

// Commission by USB. Remove all generic network management listeners.
#undef USE_WEBSERVER
#undef USE_GPIO_VIEWER
#undef USE_EMULATION
#undef USE_EMULATION_HUE
#undef USE_EMULATION_WEMO
#undef USE_EMULATION_SHELLY
#undef USE_DISCOVERY
#undef USE_TCP_BRIDGE
#undef USE_AUTOCONF
#undef USE_EXTENSION_MANAGER
#undef USE_MATTER_DEVICE
// Retain Tasmota's HTTPS client so its existing update path uses BearSSL.
// The SDK's Arduino HTTP updater expects SHA-512, which this SDK omits.
#undef USE_SERIAL_BRIDGE
#undef USE_TELNET
#undef USE_BERRY
#undef USE_IMPROV
#undef USE_RULES
#undef USE_DEVICE_GROUPS
#undef USE_TASMOTA_DISCOVERY
#undef USE_DOMOTICZ
#undef USE_HOME_ASSISTANT
#undef USE_KNX
#undef USE_ZIGBEE_EZSP_FLASH
#undef MQTT_USE
#define MQTT_USE false
#define USE_TLS
#undef TLS_HANDSHAKE_TIMEOUT
#define TLS_HANDSHAKE_TIMEOUT 5000
#undef STA_SSID1
#define STA_SSID1 ""
#undef STA_SSID2
#define STA_SSID2 ""

// Only the NTP servers configured over USB may supply site time.
#undef NTP_SERVER1
#define NTP_SERVER1 ""
#undef NTP_SERVER2
#define NTP_SERVER2 ""
#undef NTP_SERVER3
#define NTP_SERVER3 ""
#undef APP_TIMEZONE
#define APP_TIMEZONE 0
