# Licences and credits

Copyright (c) 2026 Advatek Lighting. The [MIT licence](LICENSE) covers original Gateway software and documentation unless a file or the component notices below specify other terms. Preserve the original notices in copied files. The project name and marks do not confer endorsement or trademark rights.

## SONOFF Dongle-M

The combined ESP32 application and USB recovery firmware use [GNU GPL version 3 only](LICENSES/GPL-3.0-only.txt). This follows [Tasmota's pinned project licence](https://github.com/arendst/Tasmota/blob/1e4d046ace4081112122f0a7b251c6da1dd24196/README.md#license). Theo Arends and the Tasmota contributors retain their copyrights. Advatek Community Labs modified the board configuration, recovery, networking, command handling and build integration. The [override](targets/sonoff/user_config_override.h) and [driver selection](targets/sonoff/disabled_upstream_drivers.h) files identify GPL-3.0-only. Other components keep their own notices.

| Component | Credit and terms |
| --- | --- |
| [cJSON](https://github.com/DaveGamble/cJSON/blob/c859b25da02955fef659d658b8f324b5cde87be3/LICENSE) | Dave Gamble and cJSON contributors, MIT |
| [Tasmota libraries](https://github.com/arendst/Tasmota/tree/1e4d046ace4081112122f0a7b251c6da1dd24196/lib) | See the [firmware notices](targets/sonoff/FIRMWARE-NOTICES.txt) for jsmn, base64, TasmotaPubSub, BearSSL, Unishox and the modified TLS files |
| [Arduino-ESP32](https://github.com/tasmota/arduino-esp32) and [ESP-IDF](https://github.com/tasmota/esp-idf) | Espressif Systems and contributors. The [SDK notices](targets/sonoff/SDK-NOTICES.txt) identify the Tasmota packages, [LGPL 2.1](LICENSES/LGPL-2.1.txt) and [Apache 2.0](LICENSES/Apache-2.0.txt) terms and other dependencies |
| Xtensa GCC 15.3.0 and picolibc | See the [GCC Runtime Library Exception](targets/sonoff/SDK-NOTICES.txt) and [picolibc notices](LICENSES/picolibc.txt) from the toolchain |
| MG24 Zigbee radio | The ESP32 installer leaves the vendor radio firmware in place. The experimental [virtual light](targets/sonoff/experiments/virtual-light/README.md) is separate. Silicon Labs SDKs and third-party radio images need their own review before redistribution |

Offer the exact corresponding source alongside every public firmware download at no extra charge. Keep the matching build and installation scripts, change notices, component licences and build instructions available for as long as the download is offered. See [source packaging](installer/README.md#prepare-the-dongle-m-source-download). Check the actual SDK libraries and binary components used by both environments before distribution. A passing ZIP check alone cannot establish that all redistribution conditions have been met.

### ESP32 binary review

The [Tasmota Arduino framework archive](https://github.com/tasmota/arduino-esp32/releases/tag/v3.3.12-3) has SHA-256 `1b668b929e2be33e5d894df556efd60b214d727f17768f22bbe885f534795f24`. Its ESP32 libraries include precompiled components from the [ESP-IDF distribution](https://github.com/tasmota/esp-idf/releases/tag/v5.5.5-gcc153-1). The Wi-Fi, PHY, coexistence and Bluetooth library directories contain Apache 2.0 licence texts. The Xtensa HAL archive is separate. The permission notice in its interface header applies to that source file and does not by itself settle the archive's terms.

To check the selected binary components, save the final `firmware.map` immediately after each PlatformIO build. Changing environments can remove the previous build directory. Run `python tools/audit_sonoff_sdk.py path/to/firmware.map` with the same installed SDK packages on the build machine. The tool checks the listed families against IDF, allowing for removed debug information. It reports archive hashes without exporting local paths. Review any new dependencies separately. Keep complete maps private.

For the 15 December 2026 build at Gateway revision `29529c4`, the maps show non-empty allocations from these precompiled archives.

| Image | Espressif radio archives | Xtensa |
| --- | --- | --- |
| USB recovery | `libcore.a`, `libnet80211.a`, `libpp.a` | `libxt_hal.a` |
| Application | The same three plus `libespnow.a`, `libsmartconfig.a`, `libcoexist.a`, `libphy.a`, `librtc.a`, `libbtdm_app.a` | `libxt_hal.a` |

This is a list of selected binary dependencies, not a list of user features. The SDK also supplies `libmesh.a`. Its appearance in linker metadata alone does not establish an allocation.

Before distributing the combined firmware, document how the [GPLv3 source requirements](LICENSES/GPL-3.0-only.txt) in sections 1 and 6 are met for the linked SDK components. Record where the matching editable sources are available or the specific basis for any exclusion. No project-specific linking exception was identified in the pinned Tasmota README, main sketch or licence. The GCC Runtime Library Exception covers eligible runtime code only. An SDK binary that can be downloaded during a build does not establish access to its source.

## USB installer and guides

The site bundles [ESP Web Tools](https://github.com/esphome/esp-web-tools) 10.5.2 under Apache 2.0. Advatek Community Labs changes the completion action in the staged dialog to close it and show the next setup step. The staging code places a change notice in the modified file.

The installer includes Espressif's [esptool-js](https://github.com/espressif/esptool-js), Improv Wi-Fi's serial SDK, Material Web, Lit and related packages, tslib, atob-lite, trusted types and pako. Pako includes zlib code by Jean-loup Gailly and Mark Adler. The build collects the pinned dependency notices in `install/usb/licenses/`, indexes them in `install/usb/licenses.json` and displays the texts in **Licences and credits**. The [Lit BSD notice](targets/contact/docs-site/installer/notices/lit-LICENSE) covers the pinned shim whose npm package omits it. Preserve these notices when copying the installer.

## Touch Panel and Contact Trigger

- [Touch Panel](targets/panel/LICENSE) and [Contact Trigger](targets/contact/LICENSE) retain their original MIT notices. See [Contact Trigger credits](targets/contact/THIRD_PARTY_NOTICES.md), including Serge Zaitsev's jsmn design.
- [PrimeIcons 7.0.0](targets/panel/docs/assets/primeicons/README.md) by PrimeTek supplies SVGs and derived controls. Preserve the [MIT notice](targets/panel/docs/assets/primeicons/LICENSE) in web and device packages.
- The [Montserrat font supplements](targets/panel/firmware/yc-sm43p/main/fonts/README.md) use the [SIL Open Font License 1.1](targets/panel/firmware/yc-sm43p/main/fonts/OFL.txt). Retain that notice with the fonts and panel firmware. Check [LVGL](https://github.com/lvgl/lvgl/tree/v8.4.0), ESP-IDF and supplier SDK notices against the actual panel build.
- Standalone Arduino downloads, panel install kits and embedded device pages must carry their own applicable notices. A link on the Gateway site does not update an older download.

## Artwork and supplier material

- Advatek permits reuse of the [original Gateway graphics and PixLite render](docs/assets/README.md). The [logo permission](installer/brand-notice.txt) covers copying, modification and redistribution with Gateway, including the GPL firmware and source. Advatek retains ownership and trademark rights. The graphics use rendered Forma DJR text. Font files are not supplied.
- The [Touch Panel drawings](targets/panel/docs/assets/guide/HARDWARE-NOTICE.md) and [input diagrams](targets/contact/docs/assets/hardware-schematics/README.md) are original SVG illustrations. The linked manufacturer documents remain the property of their owners.
- Review screenshots, supplier material and any included official artwork separately from software. Product and protocol names identify compatibility. The Advatek protocol reference documents are not included.
