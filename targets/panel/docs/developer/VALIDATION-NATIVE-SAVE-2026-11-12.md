# Native Save display investigation, 12 November 2026

The user clarified that Save makes the physical touchscreen scroll and flash. The earlier browser Save stability work does not qualify or resolve this physical report.

## Evidence and candidate change

The native profile Save path commits settings with NVS. The prepared board driver uses PSRAM framebuffers and internal RGB bounce buffers. Its signed-build configuration had PSRAM XiP, instruction fetching from PSRAM and read-only data in PSRAM disabled.

Espressif Systems' [ESP-IDF 5.5.1 RGB LCD guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html#bounce-buffer-with-single-psram-frame-buffer) explains that this display path cannot operate while external memory cache is disabled, including during NVS writes. It recommends PSRAM XiP to retain cache access during main-flash writes. The pinned SDK's `components/esp_psram/esp32s3/Kconfig.spiram` selects instruction and read-only-data relocation when XiP is enabled. This is a source-supported explanation matching the report, not an instrumented diagnosis of the installed panel.

The overlay now enables `CONFIG_SPIRAM_XIP_FROM_PSRAM` in its display defaults and refuses configuration if XiP or either selected feature is missing. The existing signed-build `SDKCONFIG` is updated explicitly. Only those three effective Kconfig values change. Other native application sources, board driver, display timings, framebuffers, NVS durability, profile schema, credential policy, playback policy and update partitions retain their existing behavior. No automatic LCD restart or delayed Save is added.

## Verification and limits

The first configuration attempt exercised the new refusal: the prepared build selected its separate `sdkconfig.signed`, while the ordinary SDK configuration had been edited. The next attempt lacked custom CMake options after the failed configuration invalidated its cache and was rejected by the existing signing guard. A subsequent unsigned build passed compilation but the pre-signing comparison caught a missing A4-S compatibility option. The option was restored before rebuilding. Logs, the preceding configuration/map/image and the rejected intermediate image are preserved. The final configuration is checked against every previous `ADVATEK_*` and `SDKCONFIG` option, changing only the release number. No safety guard was relaxed.

Strict TypeScript checking passed. The native application code and browser assets are unchanged, so the earlier touch and browser fixtures were not replayed as evidence for cache or physical display behavior. A host LVGL fixture cannot reproduce this flash/cache interaction.

Candidate 79 built, was signed and passed ESP32-S3 revision 2, profile schema 13 and storage layout 2 image-contract verification. The signed image is 1445888 bytes, SHA-256 `4d7d1b4d9f951e125ed97aedb239e8b368aebbd2a366188864f614f3564ca743`. The unsigned image occupies `0x160000` of its `0x500000` application slot. All 55 native overlay inputs match the prepared SDK; only `CMakeLists.txt` differs from candidate 78, and generated native artwork is unchanged. Every previous custom CMake option matches apart from release 78 becoming 79.

The ELF map reserves 851968 page-rounded bytes for instructions and 458752 for read-only data in PSRAM, totaling 1310720 bytes. Against the historically verified 8 MiB PSRAM capacity, subtracting these regions, the existing three 480 by 480 RGB565 framebuffers and the 96 KiB LVGL pool leaves an arithmetic 5597184 bytes before other allocations. This is a static budget, not a measured free heap, allocation-success or boot-performance result. Internal DMA and other runtime allocations still require hardware observation.

Private build, configuration, memory and image-contract records are referenced by `.local/current-native-save-review-path.txt`.

Physical Save repetition, retained settings after reboot, boot-time PSRAM allocation, sustained display stability and responsiveness remain unverified. The candidate is uninstalled. Automatic approval review previously rejected USB flashing with `blocked by policy`; no retry or alternate flashing route was attempted. No USB, controller, ADAR or output operations occurred in this investigation. A4-S/E16-S gates, restoration, independent cleanup and release still precede GitHub publication.
