#!/usr/bin/env python3
"""Apply the Dongle-M overlay to its pinned, disposable Tasmota checkout."""

import argparse
import base64
import hashlib
import gzip
from pathlib import Path
import re
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "core"))
from board_sources import board_sources

UPSTREAM = "1e4d046ace4081112122f0a7b251c6da1dd24196"
CJSON = "c859b25da02955fef659d658b8f324b5cde87be3"
CA_SHA256 = "221b86c50a93c056979c28e7822fd30c58c01e48b7a34b5f8c4ab78d58510344"
HEADER = '#include "pixlite_gateway_target.h"\n'


def checkout_at(path, revision):
    head = subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()
    if head != revision:
        raise SystemExit(f"{path} must be at {revision}")


def replace(path, old, new):
    source = path.read_text(encoding="utf-8")
    if source.count(new) == 1:
        return
    if source.count(old) != 1:
        raise SystemExit(f"Expected one upstream anchor in {path}")
    path.write_text(source.replace(old, new), encoding="utf-8", newline="\n")


def install_hooks(source):
    config = source / "include" / "tasmota_configurations.h"
    anchor = "#endif  // _TASMOTA_CONFIGURATIONS_H_"
    replace(config, anchor, """#if defined(PIXLITE_GATEWAY_DONGLE_M) && !defined(FIRMWARE_SAFEBOOT)
#include "disabled_upstream_drivers.h"
#endif

""" + anchor)
    header = source / "include" / "tasmota.h"
    replace(header, "const uint16_t INPUT_BUFFER_SIZE = 800; ",
            "const uint16_t INPUT_BUFFER_SIZE = 1536; ")
    driver = source / "tasmota_xdrv_driver"
    frame = driver / "xdrv_23_zigbee_5_2_converters.ino"
    anchor = "  inline uint8_t getCmdId(void) const { return cmd; }\n"
    old_frame = anchor + """  // Recognise a direct Zigbee HA On/Off command before generic conversion.
  bool isPixLiteCueFrame() const {
    return _frame_control.b.frame_type == 1 && !_frame_control.b.manuf_specific &&
           !_frame_control.b.direction && !_wasbroadcast && !groupaddr && payload.len() == 0;
  }
  uint8_t getPixLiteTransaction() const { return transactseq; }
"""
    new_frame = old_frame.replace(" && payload.len() == 0", "").replace(
        "Zigbee HA On/Off command", "Zigbee HA command")
    replace(frame, old_frame if old_frame in frame.read_text(encoding="utf-8") else anchor, new_frame)
    parser = driver / "xdrv_23_zigbee_8_parsers.ino"
    anchor = "void Z_IncomingMessage(class ZCLFrame &zcl_received) {"
    replace(parser, anchor, HEADER + anchor)
    anchor = "int32_t Z_State_Ready(uint8_t value) {"
    replace(parser, anchor, """// The pinned state machine reaches Ready after verifying coordinator network parameters.
bool pg_sonoff_direct_ready() {
  return !zigbee.init_phase;
}

""" + anchor)
    anchor = "    Z_IncomingMessage(zcl_received);\n"
    legacy_hook = """    // Resolve the radio's short address using the coordinator's paired device table.
    const Z_Device &pixlite_button = zigbee_devices.findShortAddr(srcaddr);
    if (!zigbee.init_phase && profileid == 0x0104 && msgtype == EMBER_INCOMING_UNICAST &&
        pixlite_button.valid() && pixlite_button.validLongaddr() && zcl_received.isPixLiteCueFrame()) {
      pg_sonoff_zigbee(pixlite_button.longaddr, clusterid, groupid, srcendpoint,
                       zcl_received.getCmdId(), zcl_received.getPixLiteTransaction());
    }
""" + anchor
    model_hook = legacy_hook.replace(
        "pg_sonoff_zigbee(pixlite_button.longaddr, clusterid, groupid, srcendpoint,",
        "pg_sonoff_zigbee(pixlite_button.longaddr, zigbee_devices.getModelId(srcaddr),\n"
        "                       clusterid, groupid, srcendpoint,")
    learned_hook = model_hook.replace(
        "      pg_sonoff_zigbee(", "      const auto &pixlite_payload = zcl_received.getPayload();\n      pg_sonoff_zigbee("
    ).replace("zcl_received.getCmdId(), zcl_received.getPixLiteTransaction());",
              "zcl_received.getCmdId(), zcl_received.getPixLiteTransaction(), pixlite_payload.len(),\n"
              "                       pixlite_payload.len() ? pixlite_payload.get8(0) : 0);")
    sources = parser.read_text(encoding="utf-8")
    old_hook = next((hook for hook in (model_hook, legacy_hook) if hook in sources), anchor)
    replace(parser, old_hook, learned_hook)
    impl = driver / "xdrv_23_zigbee_A_impl.ino"
    anchor = "// Web handler to refresh the map, the redirect to show map"
    replace(impl, anchor, "#ifdef USE_WEBSERVER\n" + anchor)
    anchor = "  WSContentSpaceButton(BUTTON_MAIN);\n  WSContentStop();\n}"
    replace(impl, anchor, anchor + "\n#endif  // USE_WEBSERVER")
    anchor = "bool Xdrv23(uint32_t function) {\n"
    previous_init = "  if (function == FUNC_INIT) { pg_sonoff_init(TasmotaGlobal.version); }"
    current_init = "  if (function == FUNC_INIT) { pg_sonoff_init(); }"
    if previous_init in impl.read_text(encoding="utf-8"):
        replace(impl, previous_init, current_init)
    replace(impl, anchor, HEADER + """// Verify the numeric board template against this upstream GPIO ABI.
static_assert(AGPIO(GPIO_ETH_PHY_POWER) == 5536 && AGPIO(GPIO_ETH_PHY_MDC) == 5568 &&
              AGPIO(GPIO_ETH_PHY_MDIO) == 5600 && AGPIO(GPIO_ZIGBEE_TX) == 3552 &&
              AGPIO(GPIO_ZIGBEE_RX) == 3584 && AGPIO(GPIO_ZIGBEE_RST) == 5792);
""" + anchor + current_init + """
  if (function == FUNC_EVERY_50_MSECOND) { pg_sonoff_network_poll(); }
""")

    # Capture the physical serial line before Tasmota logs it or dispatches it.
    serial = source / "tasmota_support" / "support_tasmota.ino"
    anchor = '      } else {\n        AddLog(LOG_LEVEL_INFO, PSTR(D_LOG_COMMAND "%s"), TasmotaGlobal.serial_in_buffer);'
    replace(serial, anchor, """      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteConfig ", 14)) {
        const bool saved = pg_sonoff_configure(TasmotaGlobal.serial_in_buffer + 14,
                                               TasmotaGlobal.serial_in_byte_counter - 14);
        memset(TasmotaGlobal.serial_in_buffer, 0, sizeof(TasmotaGlobal.serial_in_buffer));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteConfig %s"), saved ? "saved" : "rejected");
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteStatus")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteStatus %s"), pg_sonoff_result());
""" + anchor)
    anchor = '      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteConfig ", 14)) {'
    replace(serial, anchor, """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteCapabilities")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteCapabilities E1743"));
""" + anchor)
    anchor = '      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteCapabilities")) {'
    replace(serial, anchor, """      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteLearnStart ", sizeof("PixLiteLearnStart ") - 1)) {
        constexpr size_t prefix = sizeof("PixLiteLearnStart ") - 1;
        const bool armed = pg_sonoff_learn_start(TasmotaGlobal.serial_in_buffer + prefix,
                                                TasmotaGlobal.serial_in_byte_counter - prefix);
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteLearnStart %s"), armed ? "armed" : "rejected");
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteLearn")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteLearn %s"), pg_sonoff_learn_status());
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteLearnCancel")) {
        pg_sonoff_learn_cancel();
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteLearnCancel cancelled"));
""" + anchor)
    anchor = '      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteLearnStart ", sizeof("PixLiteLearnStart ") - 1)) {'
    browse = """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteBrowseCapabilities")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteBrowseCapabilities 1"));
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteScan")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteBrowseStart %s"), pg_sonoff_browse_start(nullptr, 0) ? "queued" : "busy");
      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteMedia ", 13)) {
        const bool queued = pg_sonoff_browse_start(TasmotaGlobal.serial_in_buffer + 13,
                                                    TasmotaGlobal.serial_in_byte_counter - 13);
        // This command contains a bearer credential. Never let it reach Tasmota's command log.
        memset(TasmotaGlobal.serial_in_buffer, 0, sizeof(TasmotaGlobal.serial_in_buffer));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteBrowseStart %s"), queued ? "queued" : "busy");
      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteBrowse ", 14)) {
        char response[360];
        char *end;
        const unsigned long index = strtoul(TasmotaGlobal.serial_in_buffer + 14, &end, 10);
        pg_sonoff_browse_read(*end ? 1025 : index, response, sizeof(response));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteBrowse %s"), response);
"""
    output = """      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteOutput ", sizeof("PixLiteOutput ") - 1)) {
        constexpr size_t prefix = sizeof("PixLiteOutput ") - 1;
        const bool queued = pg_sonoff_browse_start(TasmotaGlobal.serial_in_buffer + prefix,
                                                    TasmotaGlobal.serial_in_byte_counter - prefix, true);
        // Like media browsing, the request can contain a bearer credential.
        memset(TasmotaGlobal.serial_in_buffer, 0, sizeof(TasmotaGlobal.serial_in_buffer));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteBrowseStart %s"), queued ? "queued" : "busy");
"""
    previous_browse = browse + anchor
    replace(serial, previous_browse if previous_browse in serial.read_text(encoding="utf-8") else anchor,
            browse + output + anchor)
    anchor = '      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteBrowseCapabilities")) {'
    assistant = """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistant")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistant %u"), pg_sonoff_assistant_seconds());
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistant 0")) {
        pg_sonoff_assistant_enable(false);
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistant 0"));
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistant 1")) {
        if (pg_sonoff_assistant_enable(true)) {
          AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistant %u"), pg_sonoff_assistant_seconds());
        } else {
          AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistant ethernet"));
        }
"""
    tags = """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistantTags") ||
                 0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistantTags 0") ||
                 0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistantTags 1") ||
                 0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteAssistantTag ", sizeof("PixLiteAssistantTag ") - 1)) {
        const char *line = TasmotaGlobal.serial_in_buffer;
        constexpr size_t edit_prefix = sizeof("PixLiteAssistantTag ") - 1;
        constexpr size_t share_prefix = sizeof("PixLiteAssistantTags ") - 1;
        bool ok = true;
        if (line[edit_prefix - 1] == ' ') { ok = pg_sonoff_assistant_tag_edit(line + edit_prefix); }
        else if (line[share_prefix - 1] == ' ') { ok = pg_sonoff_assistant_tags_share(line[share_prefix] == '1'); }
        if (ok) {
          char response[864];
          pg_sonoff_assistant_tags_read(response, sizeof(response));
          AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistantTags %s"), response);
        } else {
          AddLog(LOG_LEVEL_INFO, PSTR("PixLiteAssistantTags rejected"));
        }
"""
    settings = """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteProfile")) {
        char response[1800];
        pg_sonoff_profile_read(response, sizeof(response));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteProfile %s"), response);
      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteProfileClear")) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteProfileClear %s"), pg_sonoff_profile_clear() ? "cleared" : "rejected");
"""
    # Upgrade the previous overlay as a single block. Repeated preparation
    # must leave exactly one handler for each serial command.
    source_text = serial.read_text(encoding="utf-8")
    for size in (600, 1024):
        prior_settings = settings.replace("char response[1800];", f"char response[{size}];")
        if prior_settings in source_text:
            replace(serial, prior_settings, settings)
            source_text = serial.read_text(encoding="utf-8")
    installed = assistant + tags + anchor
    replace(serial, installed if installed in source_text else anchor, settings + installed)
    anchor = '      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteProfile")) {'
    replace(serial, anchor, """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteZigbeeMode")) {
        // This build retains the direct Zigbee coordinator. Advertise a
        // switch target only when the radio can enter it and recover.
        const bool ready = pg_sonoff_direct_ready();
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteZigbeeMode {\\"active\\":%s,\\"available\\":[\\"direct\\"],\\"state\\":\\"%s\\"}"),
               ready ? "\\"direct\\"" : "null", ready ? "ready" : "starting");
      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteZigbeeMode ", sizeof("PixLiteZigbeeMode ") - 1)) {
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteZigbeeModeSet rejected"));
""" + anchor)

    anchor = '      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLiteZigbeeMode")) {'
    replace(serial, anchor, """      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteName ", sizeof("PixLiteName ") - 1)) {
        const char *name = TasmotaGlobal.serial_in_buffer + sizeof("PixLiteName ") - 1;
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteNameResult %s"), pg_sonoff_set_name(name) ? "saved" : "rejected");
""" + anchor)

    anchor = '      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteName ", sizeof("PixLiteName ") - 1)) {'
    replace(serial, anchor, """      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteWeb ", sizeof("PixLiteWeb ") - 1)) {
        const bool saved = pg_lan_set(TasmotaGlobal.serial_in_buffer + sizeof("PixLiteWeb ") - 1);
        memset(TasmotaGlobal.serial_in_buffer, 0, sizeof(TasmotaGlobal.serial_in_buffer));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLiteWebResult %s"), saved ? "saved" : "rejected");
""" + anchor)

    anchor = '      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLiteWeb ", sizeof("PixLiteWeb ") - 1)) {'
    replace(serial, anchor, """      } else if (0 == strcmp(TasmotaGlobal.serial_in_buffer, "PixLitePeers")) {
        static char response[1984];
        pg_sonoff_peers_read(response, sizeof(response));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLitePeers %s"), response);
      } else if (0 == strncmp(TasmotaGlobal.serial_in_buffer, "PixLitePeer ", sizeof("PixLitePeer ") - 1)) {
        const bool saved = pg_sonoff_peer(TasmotaGlobal.serial_in_buffer + sizeof("PixLitePeer ") - 1);
        memset(TasmotaGlobal.serial_in_buffer, 0, sizeof(TasmotaGlobal.serial_in_buffer));
        AddLog(LOG_LEVEL_INFO, PSTR("PixLitePeerResult %s"), saved ? "saved" : "rejected");
""" + anchor)

    ethernet = driver / "xdrv_82_esp32_ethernet.ino"
    anchor = "void EthernetConfigChange(void) {"
    replace(ethernet, anchor, """// Only the gateway's main loop calls this. Reuse the native Ethernet
// settings, so the existing USB commands can still inspect and recover them.
bool pg_sonoff_apply_assistant_network(uint32_t address, uint32_t mask, uint32_t gateway) {
  if (!ETH.linkUp() || eth_config_change) { return false; }
  std::unique_ptr<TSettings> readback(new (std::nothrow) TSettings);
  if (!readback) { return false; }
  constexpr size_t settings_count = 3;
  uint32_t previous[settings_count];
  memcpy(previous, Settings->eth_ipv4_address, sizeof(previous));
  const uint32_t requested[settings_count] = {address, gateway, mask};
  const uint32_t dns1 = Settings->eth_ipv4_address[3], dns2 = Settings->eth_ipv4_address[4];
  memcpy(Settings->eth_ipv4_address, requested, sizeof(requested));
  if (ETH.config(address, gateway, mask, dns1, dns2)) {
    SettingsSave(0);
    // DHCP may already have refreshed gateway and mask in the event handler.
    const size_t count = address ? settings_count : 1;
    if (SettingsRead(readback.get(), sizeof(TSettings)) &&
        memcmp(readback->eth_ipv4_address, requested, count * sizeof(uint32_t)) == 0) { return true; }
  }
  memcpy(Settings->eth_ipv4_address, previous, sizeof(previous));
  ETH.config(previous[0], previous[1], previous[2], dns1, dns2);
  SettingsSave(0);
  return false;
}

""" + anchor)
    # Saved file timestamps also initialise libc time. Only a successful site
    # NTP exchange can arm the gateway after a cold boot.
    wifi = source / "tasmota_support" / "support_wifi.ino"
    anchor = '      RtcSync("NTP");'
    replace(wifi, anchor, anchor + "\n      pg_sonoff_site_time_synced();")
    start = wifi.read_text(encoding="utf-8")
    if "char fallback_ntp_server[2][32];" in start:
        block = start[start.index("  char fallback_ntp_server[2][32];"):]
        old = block[:block.index("  if (!WifiHostByName")]
        replace(wifi, old, """  const char *ntp_server = nullptr;
  for (uint32_t i = 0; i < MAX_NTP_SERVERS; i++) {
    ntp_server_id %= MAX_NTP_SERVERS;
    ntp_server = SettingsText(SET_NTPSERVER1 + ntp_server_id);
    if (ntp_server[0]) { break; }
    ntp_server_id++;
  }
  if (!ntp_server || !ntp_server[0]) { return 0; }
""")
    elif "const char *ntp_server = nullptr;" not in start:
        raise SystemExit("Site NTP anchor is missing")

    settings = source / "tasmota_support" / "settings.ino"
    replace(settings, "  flag4.network_wifi |= 1;", "  flag4.network_wifi = 0; // Ethernet only for this target.")
    main = source / "tasmota.ino"
    anchor = '#include "include/tasmota.h"                // Enumeration used in my_user_config.h'
    # Retain the upstream include hook on an already prepared checkout.
    replace(main, anchor, anchor + "\n" + HEADER.rstrip())
    anchor = "void setup(void) {\n"
    replace(main, anchor, """#ifdef FIRMWARE_SAFEBOOT
#include "esp_rom_sys.h"
#endif

""" + anchor + """#ifdef FIRMWARE_SAFEBOOT
  // Leave Ethernet, Wi-Fi and the radio idle. Skip Tasmota settings and services.
  // Recovery writes use the ESP32 ROM downloader through the USB bridge.
  esp_rom_printf("PixLite Gateway USB recovery\\r\\n");
  return;
#endif
""")
    anchor = "void loop(void) {\n"
    replace(main, anchor, anchor + """#ifdef FIRMWARE_SAFEBOOT
  // Allow the RTOS idle task to run while waiting for a USB reset to ROM.
  vTaskDelay(pdMS_TO_TICKS(1000));
  return;
#endif
""")
    anchor = "  WifiConnect();"
    replace(main, anchor, """  // The bench target has USB recovery. Discard stock settings and the
  // generic boot-loop fallback flags that would enable network control paths.
  Settings->flag4.network_wifi = 0;
  Settings->flag.mqtt_enabled = 0;
  Settings->flag.mqtt_serial = 0;
""" + anchor)
    esp32 = source / "include" / "tasmota_configurations_ESP32.h"
    anchor = "#endif  // ESP32\n#endif  // _TASMOTA_CONFIGURATIONS_ESP32_H_"
    replace(esp32, anchor, """// The base image can re-enable these after user_config_override.h.
#ifdef PIXLITE_GATEWAY_DONGLE_M
#undef USE_KNX
#undef USE_MODBUS_BRIDGE
#endif

""" + anchor)

    # The pinned Xtensa build can put this wrapper inside SettingsText. This
    # image uses Arduino delay directly because the Tasmota loop WDT is off.
    timing = source / "tasmota_support" / "support.ino"
    anchor = "// patching delay(uint32_t ms)\n"
    replace(timing, anchor, """#if defined(PIXLITE_GATEWAY_DONGLE_M) && defined(USE_ESP32_WDT)
#error Dongle-M must retain the loop watchdog delay wrapper if the loop watchdog is enabled
#endif
#ifndef PIXLITE_GATEWAY_DONGLE_M
""" + anchor)
    anchor = "#endif\n}\n\n#endif // ESP32"
    replace(timing, anchor, "#endif\n}\n#endif // PIXLITE_GATEWAY_DONGLE_M\n\n#endif // ESP32")

    # On the Dongle-M, driving GPIO12 high during the reset on GPIO15 starts
    # the MG24 Gecko bootloader. Keep the radio in application mode for EZSP.
    radio = driver / "xdrv_23_zigbee_9_serial.ino"
    anchor = "    digitalWrite(Pin(GPIO_ZIGBEE_RST, 1), 1);\n"
    replace(radio, anchor, """#ifdef PIXLITE_GATEWAY_DONGLE_M
    digitalWrite(Pin(GPIO_ZIGBEE_RST, 1), 0);
#else
""" + anchor + "#endif\n")


def compact_module(source):
    # Trim indentation and standalone developer comments only in line-oriented
    # modules. Keep every newline for automatic semicolon insertion. If a file
    # can contain multiline literals, block comments or licence text, leave it
    # intact rather than interpreting JavaScript inside the firmware builder.
    if any(token in source for token in ('`', '/*', '\\\n', '\r', '\u2028', '\u2029')) or \
            re.search(r'copyright|@license|@preserve|SPDX-', source, re.I):
        return source
    lines = (line.lstrip(' \t') for line in source.split('\n'))
    return '\n'.join('' if line.startswith('// ') else line for line in lines)


def workspace_html():
    web = ROOT / "targets" / "sonoff" / "web"
    shared = ROOT / "installer"
    modules = [shared / "theme.mjs", shared / "device-nav.mjs", shared / "progress.mjs",
               shared / "cue-editor.mjs", web / "editor.mjs"]
    script = "\n".join(compact_module(path.read_text(encoding="utf8")) for path in modules)
    style = "\n".join(path.read_text(encoding="utf8") for path in
                      (shared / "workspace.css", shared / "device.css", web / "editor.css"))
    # Keep both official marks local. The device serves a single gzip document.
    header = (shared / "device-header.html").read_text(encoding="utf8")
    header = header.replace("{{device}}", "SONOFF Dongle-M MG24").replace("{{meta}}", "build")
    for variant in ("standard", "white"):
        logo = f"advatek-logo-{variant}.webp"
        header = header.replace(logo, "data:image/webp;base64," + base64.b64encode((shared / logo).read_bytes()).decode())
    html = (web / "index.html").read_text(encoding="utf8").replace("<!--DEVICE_HEADER-->", header)
    html = html.replace("/*SCRIPT*/", script).replace("/*STYLE*/", style)
    return html, base64.b64encode(hashlib.sha256(script.encode()).digest()).decode()


def workspace_assets():
    # The device needs no CDN or hosted scripts. Pin the exact module bytes.
    html, digest = workspace_html()
    csp = f"default-src 'none'; script-src 'sha256-{digest}'; style-src 'unsafe-inline'; img-src data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'"
    data = gzip.compress(html.encode(), compresslevel=9, mtime=0)
    return data, csp


def workspace_header():
    data, csp = workspace_assets()
    literal = ",\n".join(", ".join(str(b) for b in data[i:i+24]) for i in range(0, len(data), 24))
    return f'#pragma once\nstatic const char pg_workspace_csp[] = "{csp}";\nstatic const unsigned char pg_workspace[] = {{\n{literal}\n}};\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tasmota", type=Path, required=True)
    parser.add_argument("--cjson", type=Path, required=True)
    parser.add_argument("--ca", type=Path, required=True, help="Advatek public device root CA PEM")
    args = parser.parse_args()
    checkout_at(args.tasmota, UPSTREAM)
    checkout_at(args.cjson, CJSON)
    apply_overlay(args)


def apply_overlay(args):
    """Prepare a checked checkout or clean files exported from the same Git pins."""
    pem = args.ca.read_bytes().replace(b"\r\n", b"\n")
    envelope = re.fullmatch(rb"-----BEGIN CERTIFICATE-----\n([A-Za-z0-9+/=\n]+)-----END CERTIFICATE-----\n?", pem)
    der = base64.b64decode(envelope[1].replace(b"\n", b"")) if envelope else b""
    if hashlib.sha256(der).hexdigest() != CA_SHA256:
        raise SystemExit("Expected the pinned Advatek public device root CA in PEM format")

    # The pinned ESP32 SDK ships a stub for the WebSocket accept hash.
    # Only the normal application links our BearSSL implementation. Do not
    # alter the USB recovery environment or the installed framework.
    link = args.tasmota / "pio-tools" / "post_esp32.py"
    anchor = "env = DefaultEnvironment()"
    replace(link, anchor, anchor + """
if env.subst("$PIOENV") == "tasmota32":
    env.AppendUnique(LINKFLAGS=["-Wl,--wrap=esp_crypto_sha1"])
""")
    source = args.tasmota / "tasmota"
    target = ROOT / "targets" / "sonoff"
    for file in board_sources("sonoff-dongle-m-mg24", "sonoff"):
        shutil.copyfile(file, source / file.name)
    (source / "pixlite_workspace.h").write_text(workspace_header(), encoding="ascii", newline="\n")
    for name in ("pixlite_lan.cpp", "pixlite_lan.h", "pixlite_digest.h", "pixlite_gateway_target.cpp", "pixlite_gateway_target.h", "pixlite_socket.h", "pixlite_cue_queue.h", "pixlite_cue_receipt.h", "pixlite_cue_bank.h", "pixlite_record.h", "pixlite_target_names.h", "pixlite_zigbee.h", "pixlite_adar.cpp", "pixlite_adar.h"):
        shutil.copyfile(target / "src" / name, source / name)
    shutil.copyfile(target / "user_config_override.h", source / "user_config_override.h")
    shutil.copyfile(target / "disabled_upstream_drivers.h", source / "include" / "disabled_upstream_drivers.h")
    for name in ("cJSON.c", "cJSON.h"):
        shutil.copyfile(args.cjson / name, source / name)
    literal = "\n".join("    " + ", ".join(f"0x{byte:02x}" for byte in der[i:i + 16]) + ","
                        for i in range(0, len(der), 16))
    (source / "pixlite_public_ca.h").write_text(
        "#pragma once\nstatic const unsigned char pg_advatek_ca[] = {\n" + literal + "\n};\n", encoding="ascii"
    )
    install_hooks(source)
    replace(args.tasmota / "platformio_tasmota32.ini",
            "                              -Wl,--wrap=delay              ; void delay(uint32_t ms)\n",
            "                              ; Dongle-M uses the Arduino delay directly.\n")
    factory = args.tasmota / "pio-tools" / "post_esp32.py"
    anchor = "    if(exists(safeboot_fw_name)):\n"
    old_recovery_path = '        local = Path(env.subst("$BUILD_DIR")).with_name("tasmota32-safeboot") / "firmware.bin"\n'
    local_recovery_path = """        # The Arduino framework swap can clear the other environment's .pio cache.
        local = Path(env.subst("$PROJECT_DIR")) / "build_output" / "firmware" / "tasmota32-safeboot.bin"
"""
    if old_recovery_path in factory.read_text(encoding="utf-8"):
        replace(factory, old_recovery_path, local_recovery_path)
    replace(factory, anchor, '    if env["PIOENV"] == "tasmota32":\n' + local_recovery_path + """        if not local.is_file():
            raise RuntimeError("Build the Dongle-M USB recovery (tasmota32-safeboot) first")
        recovery = local.read_bytes()
        if not recovery.startswith(b"\\xe9") or b"PixLite Gateway USB recovery\\r\\n\\0" not in recovery:
            raise RuntimeError("Local Dongle-M USB recovery was not built with the gateway overlay")
        # The upstream recovery environment targets the single-core variant.
        # Embed its local output into the classic ESP32 factory layout explicitly.
        Path(safeboot_fw_name).write_bytes(recovery)
        return True
""" + anchor)
    tls = args.tasmota / "lib/lib_ssl/tls_mini/src"
    header = tls / "WiFiClientSecureLightBearSSL.h"
    anchor = "    void setDomainName(const char * domain) {\n"
    replace(header, anchor, "    void setKeyExchange(const br_ec_impl *implementation) { _key_exchange = implementation; }\n" + anchor)
    anchor = "    uint32_t _loopTimeout;"
    replace(header, anchor, "    const br_ec_impl *_key_exchange = nullptr;\n" + anchor)
    anchor = "    br_ssl_client_base_init(_sc.get(), _rsa_only);\n"
    replace(tls / "WiFiClientSecureLightBearSSL.cpp", anchor,
            anchor + "    if (_key_exchange) br_ssl_engine_set_ec(_eng, _key_exchange);\n")
    print(f"Prepared local ESP32 build in {args.tasmota.resolve()}")


if __name__ == "__main__":
    main()
