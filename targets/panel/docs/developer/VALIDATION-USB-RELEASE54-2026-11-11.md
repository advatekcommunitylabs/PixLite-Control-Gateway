# Release 54 USB installation

Date: 11 November 2026. Target: the authorised Portworld YC-SM43P connected by USB, with no Ethernet connection.

## Change and checks

Release 54 contains the reviewed release 53 ADAR settings and a display-memory correction. The [failed release 53 record](VALIDATION-USB-RELEASE53-2026-11-11.md) preserves the actual failure and recovery evidence. The same 96 KiB LVGL TLSF pool now uses CPU-accessible PSRAM through the pinned LVGL 8.4 pool-allocation hook. It remains bounded and has application lifetime. Allocation failure aborts startup rather than consuming internal DMA memory. Reinitialization reuses the pool; a changed requested bound is refused. The RGB framebuffers, 40-line bounce configuration, display timing and touch driver are unchanged.

The protocol runner passes an actual-header fixture for PSRAM-only capability selection, allocation failure, reuse and changed-size refusal. Its existing profile migration, authentication, ADAR, network, controller and OTA fixtures also pass. The linked image no longer contains the 98,304-byte internal `work_mem_int` array. All 54 staged overlay files match the source. ESP-IDF 5.5.1 built the candidate successfully. The bootloader is byte-identical to the rollback-enabled bootloader already checked on the panel.

The signed application is release 54, 1,445,888 bytes, SHA-256 `d457ba5cdbfc0d7c6a184fbc63556d3333e265edbb69f85dc709aab934783623`. Signature, board, chip revision, release, schema 11 and storage contract 2 preflight passed with the existing bench signing key. Raw images and keys remain private and untracked.

Strict TypeScript, 907 catalogue entries and all 88 Node tests passed before this native-only correction. The native host suite passed. Current installed Network browser fixtures passed both widths in Chromium, Firefox and WebKit; the guide passed 132 layouts and eight flows per engine. The installed ten-asset package is unchanged by the pool correction and remains within its existing size limits. These are local software results.

## Physical results

The exact target, chip revision, security state and flash capacity were checked again before writing. Release 54 replaced only the failed trial app and its OTA selection record. Device MD5 readback matched the signed application. The bootloader, partition table, identity, old working app and filesystem matched the retained images.

The first boot loaded `ota_0` at `0x20000`, initialized the display with its unchanged 40-line bounce configuration, registered touch, started the HTTP service and loaded the original profile revision 6 with brightness 85 percent. The main initial internal heap region increased from 104 KiB in the failed image to 200 KiB. The first frame was drawn, and the application explicitly accepted its trial image.

A separate readback observed the new OTA record in VALID state. Another USB reset booted the same release from `ota_0`, again loaded the same profile, registered touch, started the service and drew its first frame without a startup fault. Both serial sessions were closed afterward. Parsed NVS readback retained every previous key/value, including every byte of the original schema 1 profile. The new profile namespace is initialized; no explicit Save of a new schema 11 record was performed. A4-S compatibility remains off. Human assessment of the physical layout and navigation was requested and is recorded separately from firmware logs.

Raw images, maps, ELF files, USB transcripts, private identity and device-specific settings remain outside tracked files. The saved-data audit and the two successful boot reports are retained locally.

## Remaining gates

USB boot and flash readback do not establish Ethernet reachability, actual HTTP sign-in, Assistant visibility, ADAR IP changes, live PixLite discovery, controller TLS or output. A4-S compatibility remains off by default. Wi-Fi and Bluetooth remain disabled. Complete mock parity, physical gesture quality, measured LCD colour and brightness, interrupted-upload recovery and long-running stability remain separate gates.
