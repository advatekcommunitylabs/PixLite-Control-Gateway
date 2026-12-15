# Release 53 USB installation

Date: 11 November 2026. Target: the authorised Portworld YC-SM43P, ESP32-S3 revision 0.2, connected by USB. Ethernet is disconnected. This record distinguishes software checks from physical installation and later network qualification.

## Software checks

- Strict TypeScript, catalogue checks and all 88 Node tests passed. The native LVGL host suite and protocol host suite passed. The latter checked the compiled release 53 descriptor against profile schema 11 and storage contract 2.
- Installed Network fixtures passed at 1440 and 390 pixels in Chromium, Firefox and WebKit, including the new administrator-gated ADAR setting. Guide checks passed 132 layouts and eight flows per engine.
- The installed web package contains ten assets, 422,631 raw bytes, 124,906 gzip bytes and 128,190 stored bytes including its manifest. Existing size limits were retained.
- The final native app built with ESP-IDF 5.5.1. All 53 staged overlay files matched the source byte for byte. Signing fixtures passed trusted-image, wrong-key, corruption, truncation, board, schema, storage and release checks.
- The signed application is release 53, 1,445,888 bytes, SHA-256 `38d6ddbc884dcd82a9def96c2b2fe96f1b9dd3b88db2bae0fb5d5eb9ea83addb`. Wi-Fi and Bluetooth remain disabled. A4-S compatibility is compiled in and remains off by default.

## Backup and migration

A current 16 MiB USB backup matched the device's own full-flash MD5 and a local SHA-256 check. Raw images, keys, setup codes and captures remain private and untracked.

The actual old table has six entries. Every existing partition entry is preserved. The added identity and profile ranges were erased before installation. The retained certificate, private key and initial code were found in the old application and reused, without generating replacement credentials. The old NVS contains a 1,416-byte schema 1 profile at revision 6 and brightness 85 percent. Current code migrates that record in memory and retains the original bytes for rollback.

The previous Advatek app in `ota_1` and the storage filesystem are retained. The new signed app is installed in `ota_0`, with the reviewed rollback-enabled bootloader, new table and a read-only provisioned identity partition. The 256 KiB profile partition is initialized by the application in a previously erased range.

The first USB helper invocation stopped before the flash operation because it attempted to upload an already resident RAM loader. Its failed report and exact helper source were retained. The corrected helper explicitly reuses the existing loader and repeats all pre-write device and range checks.

## Physical results

The exact USB writes and device readback passed. A deliberately pending trial was marked aborted by the bootloader, which loaded the retained old app at `0x520000`. The old profile revision 6, pointer registration and first frame were observed.

Selecting release 53 as a new trial exposed a physical startup failure: `lcd_rgb_panel_alloc_frame_buffers` could not allocate a bounce buffer. The app aborted before profile, identity or network startup. Its backtrace resolves to the display initialization call in `app_main`. The bootloader then returned to the old app, which again loaded the original profile and drew its first frame. Release 53 did not reach its health acceptance and is not a working installed release.

The linked image placed the fixed 96 KiB LVGL pool in internal BSS. The boot log showed only 104 KiB in the main initial internal heap region, versus 198 KiB for the retained old application. This motivates the separate release 54 correction: allocate the same bounded CPU-only LVGL pool in PSRAM, preserving the display's DMA buffers and timing. The failed image, ELF, map, raw boot transcript and reports are retained privately. Release 53 is not retried or relabelled as passing.

## Remaining boundaries

Live HTTP access, ADAR client discovery, Assistant listing and IP changes, actual Ethernet address trials, controller HTTPS and output behavior remain untested on this USB-only connection. The controlled pending-trial rollback check does not qualify every interrupted-write or file-upload recovery case. Physical gesture quality, complete feature parity and measured LCD colour/brightness remain separate gates.
