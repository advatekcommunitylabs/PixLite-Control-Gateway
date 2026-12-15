# Sources and evidence limits

Checked 23 October 2026. No supplier marketing text is treated as board qualification. No protocol source is treated as permission to access a device.

## Primary sources

1. **Sunworld Technology Limited**, product listing, publication date unavailable. [ESP32-S3 Smart Gateway Central Control Panel](https://www.alibaba.com/product-detail/ESP32-S3-Smart-Gateway-Central-Control_1601925840388.html). Read in a browser. Visible model selection YC-SM43PESP32; attributes advertise ESP32-S3, FreeRTOS, 480 × 480 IPS touch, Wi-Fi/BT/Ethernet, RJ45 and RS485. The exact purchased options, schematic and SDK were not inspected.
2. **Advatek Lighting**, *PixLite Mk3 API*, API v1.9, document V20260617, 17 June 2026, 136 pages. Exact user-supplied versioned PDF consulted locally. SHA-256: `f859f89a8fe1806181ff4a3bbd9c836559b42542cc760483a44cda7365976e41`. Relevant sections: 3.1, 4, 6, 7.7, 7.8, 7.9.5, 7.11, 7.14.1 and 7.15. Printed pages 78 and 97 visually checked for playback and programmed-intensity table structure.
3. **Advatek Lighting**, *Advatek Discovery and Recovery Protocol*, document V1.0, V20211022, 22 October 2021, 11 pages. Exact user-supplied versioned PDF consulted locally. SHA-256: `fd82dd725b08dfd316a2b61935b47b3f600d4fb551c6672736d2fa9250c88b17`. Relevant sections 3 to 5.1. Printed page 5 visually checked, including wire version `0x0101` and response ID `0x2102`.
4. **Advatek Community Labs**, [Contact Trigger source baseline](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger/tree/37b428909523bf1570f83423e1d005cb2b6b33bc), commit `37b428909523bf1570f83423e1d005cb2b6b33bc`, accessed 23 October 2026. README and architecture/local API documentation informed the user journey and reuse review. Existing project behaviour does not establish panel compatibility.
5. **LVGL project**, [LVGL 9.4 display setup](https://lvgl.io/docs/open/9.4/details/main-modules/display/setup.html), publication date unavailable, accessed through Context7. Supports general draw-buffer/render-mode planning. No LVGL version is pinned for this board yet.
6. **Espressif Systems**, [ESP32-S3 RGB LCD documentation, ESP-IDF v6.0.2](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html), publication date unavailable. Supports general framebuffer/PSRAM bandwidth considerations. This is not the chosen SDK version or proof the panel uses RGB.
7. **Vite project**, [Building for Production](https://github.com/vitejs/vite/blob/main/docs/guide/build.md), publication date unavailable, accessed through Context7. Establishes that Vite emits a static application bundle. Embedded asset size and firmware packaging still require measurement.
8. **Advatek Lighting**, *External Brand Guidelines*, version 1.2 (2025), Brand Hub copy. Read through the SharePoint connector on 23 October 2026; file metadata last modified 18 August 2025. Sections 1 to 3 and 5 establish logo treatment, palette, typography and product naming. The document and brand fonts are not redistributed here. Source access requires Advatek Brand Hub permissions.
9. **Advatek Toolbox maintainers**, private `JamesAdvatek/advatek-toolbox` main commit `d30c69d4917c85df5c9fa550f119e1ddc93c7729`, inspected through authenticated GitHub CLI after the connector returned 404. Files checked: `packages/theme/src/index.ts`, `packages/vue-ui/src/styles.css`, SHOWTime Studio and Pixel Refresh Rate Lookup package manifests, and the archived 9 July 2026 Color Tuning Wizard icon audit. Local checkout `31e4e49cb3bc1d2177ebd682fd269d6cbded6cdd` supplied initial discovery only; remote files establish the current findings. No private code is copied here.
10. **Advatek Lighting**, *Advatek Toolbox Overview*, Confluence content ID `2193457161`, last edited 17 June 2026, read on 23 October 2026. Confirms the Brand Hub palette, naming and general font baseline. It does not resolve the later UI font implementation difference.
11. **PrimeTek**, [PrimeVue 4 icon documentation](https://v4.primevue.org/icons/) and [PrimeIcons 7.0.0 MIT license](https://raw.githubusercontent.com/primefaces/primeicons/7.0.0/LICENSE), publication dates unavailable. Versioned SVG source retrieved at commit `8257188285aea5a50ebbd340d71c9f673e8c0323`. The subset, upstream notice and hashes are in [assets/primeicons](assets/primeicons/README.md).

## Assistant discovery investigation, 23 October 2026

- **Advatek Lighting**, installed Advatek Assistant package version 1.1.4. Read-only static inspection of package metadata, bundled discovery/registry, renderer and embedded-web paths. Archive and member hashes are recorded in [ADAR-RESPONDER.md](ADAR-RESPONDER.md). This establishes only the inspected build's code paths, not observed UI compatibility or the current public download version. No installed files were changed and Assistant was not launched for this work.
- **Advatek Lighting**, [AA3-111](https://advatek.atlassian.net/browse/AA3-111), last updated 19 February 2025, historical Discovery Response schema compatibility issue; [AA3-319](https://advatek.atlassian.net/browse/AA3-319), last updated 5 February 2026 UTC, discovery/registry separation; [AA3-694](https://advatek.atlassian.net/browse/AA3-694), last updated 9 October 2026, documents OEM filtering in later development work. Read through the Atlassian connector. Issue status alone is not shipping evidence.
- **Advatek Lighting**, *Core Data Structures Design - AA3*, Confluence ID `1847492609`, 23 September 2025, and *AA3 Phase 2 Key Functionality*, ID `1889370116`, last updated 21 October 2025. Design context only; not used to claim deployed support for this panel.
- **Advatek Lighting**, [software downloads](https://www.advateklighting.com/downloads/software), accessed 23 October 2026. Confirms an Assistant 3 download entry, but the inspected page did not establish its current version. The update-feed read was unavailable. No current-version claim is inferred.

The ADAR response-field table on printed PDF page 6 was visually checked during this investigation. The local Contact Trigger `AdarPacket.h` and `AdarCodec.h` were inspected to distinguish its existing discovery client from the new responder requirement; no sibling code was changed.

## Flashing-documentation follow-up, 25 October 2026

- **Portworld / Sunworld Technology Limited**, [YC-SM43P ESP32 product page](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/),
  publication date unavailable. Inspected Type-C power/debug claim and the
  product specification. No linked SDK, board-specific flash map or download
  sequence was found on that page. Generic Android FAQ answers are not an
  ESP32 flashing reference. The user confirmed no supplier manual or SDK had
  been supplied beyond the product listing.
- **Espressif Systems**, [Flash Download Tool User Guide](https://docs.espressif.com/projects/esp-test-tools/en/latest/esp32/production_stage/tools/flash_download_tool.html),
  publication date unavailable. Supports the descriptions of the Windows tool's
  chip, work-mode, file/address, port and programming controls, not values for
  this board.
- **Espressif Systems**, [ESP32-S3 esptool basic commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html)
  and [installation guide](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/installation.html),
  publication dates unavailable. Confirms that write operations use file/offset
  pairs from the SDK documentation and provides official tool setup references.
  No generic offset example has been adopted as this panel's flash map.

## Access and redistribution

The [Portworld YC-SM43P ESP32-S3 SDK](https://github.com/portworld-solu/YC-SM43P-ESP32-S3/tree/c185ad79636da9c041f95e51bf328103464465b2), supplier commit `c185ad79636da9c041f95e51bf328103464465b2` dated 28 October 2026, supplies the 395HSD board profile, pinout and schematic excerpts. The 4 November bench build used the [Espressif ESP-IDF v5.5.1 release](https://github.com/espressif/esp-idf/releases/tag/v5.5.1). Supplier code redistribution terms still need confirmation.

The authoritative protocol PDFs and searchable extracts remain in the shared local project reference collection. They have not been copied into this repository. Contributors must obtain the appropriate references from Advatek before implementing wire details; if a table is unavailable or ambiguous, record the gap rather than guessing. Do not commit private paths or internal library links.

This plan cites filenames, versions, sections and hashes so the implementation can be checked against the same documents without redistributing them. Public documentation and redistributable fixtures will be needed before an external contributor can reproduce protocol checks fully.

## Current evidence

The [panel bring-up record](HARDWARE.md#bench-bring-up-4-november-2026) covers the SDK build, USB recovery preparation, display, touch and Ethernet on the delivered unit. Live discovery, controller connections and lighting output fall outside that record. Limits and performance figures in the plan are proposals.
