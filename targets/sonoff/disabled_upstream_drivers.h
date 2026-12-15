/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

// The Dongle-M uses Ethernet and the MG24 UART. Keep LittleFS for the
// Zigbee device table, and omit drivers for peripherals this board lacks.
// Apply this after Tasmota's board defaults, which enable SPI and SD again.
#undef USE_I2C
#undef USE_SPI
#undef USE_SDCARD
#undef USE_SD_MMC
#undef USE_MCP23XXX_DRV
#undef USE_SHELLY_PRO
#undef USE_SPI_LORA
#undef USE_LORA_SX126X
#undef USE_LORA_SX127X
#undef USE_LORAWAN_BRIDGE
#undef USE_ESP32_TWAI
#undef USE_MODBUS_BRIDGE
#undef USE_ENERGY_SENSOR
#undef USE_IR_REMOTE
#undef USE_IR_RECEIVE
#undef USE_DALI
#undef USE_KNX
#undef USE_SONOFF_RF
#undef USE_SONOFF_SC
#undef USE_SONOFF_IFAN
#undef USE_TUYA_MCU
#undef USE_RC_SWITCH
#undef USE_RF_SENSOR
#undef USE_ARILUX_RF
#undef USE_AC_ZERO_CROSS_DIMMER
#undef USE_PWM_DIMMER
#undef USE_SHUTTER
#undef USE_LIGHT
#undef USE_WS2812
#undef USE_BLE_ESP32
#undef USE_IBEACON
#undef USE_COUNTER
#undef USE_ADC
#undef USE_DS18x20
#undef USE_DHT
#undef USE_MAX31855
#undef USE_HX711
#undef USE_SR04
#undef USE_MHZ19
#undef USE_SENSEAIR
#undef USE_CM110x
#undef USE_PMS5003
#undef USE_NOVA_SDS
#undef USE_HPMA
#undef USE_MP3_PLAYER
#undef USE_DISPLAY_TM1621_SONOFF
