# Installation implementation and qualification

Updated 14 November 2026. This is the implementation brief behind
[Initial installation](../guide/installation.md), not a flashing recipe.

## Hardware and listing

Use this concise listing:

> **PixLite Mk3 Touch Panel for Portworld YC-SM43P.** Ethernet lighting controls
> for an ESP32-S3, 4-inch, 480 × 480 touchscreen, configured through a local web
> interface. Community beta candidate; general installation package pending.

The bench unit uses the supplier's **395HSD SDK profile**, 16 MiB flash and
8 MiB PSRAM. The physical PCB revision is not independently confirmed.
Do not list generic ESP32-S3 panels as supported. Historical Sunworld candidate
photos retain their original attribution and are not exact-board evidence.

## Current evidence

- Native firmware uses **ESP-IDF 5.5.1 and LVGL 8.4.0**, rather than Arduino.
- Release 84 is signed, USB-installed and separately read back and rebooted.
  Identity, settings, storage, bootloader and partition bytes were preserved.
- This is one-unit bench evidence. The current tools bind that unit's identity
  and private files; they are not a distributable installer.
- Signed inactive-slot application staging exists in the installed web UI.
  A complete consumer web-update, rollback and recovery flow still needs qualification.
- Controller verification currently fails on the bench. Catalogue, output and
  restoration acceptance must not be inferred from a successful firmware flash.

See the [release 84 record](VALIDATION-UI-ALIGNMENT84-2026-11-14.md) and
[firmware project](../../firmware/yc-sm43p/README.md).

## Agreed installation journey

**Lead with a browser USB installer, with a downloadable offline fallback.**
Distribute prebuilt firmware so users do not install a compiler or edit code.

| Stage | User experience | Required implementation |
| --- | --- | --- |
| Choose | Confirm Portworld YC-SM43P and supported board variant | Exact model/profile listing; chip detection alone cannot identify the board |
| Connect | Select the USB port | Tested cable/power, driver and download-mode instructions |
| Preserve | Save a private recovery backup | Verified readback and explicit handling of supplier firmware, identity and settings |
| Install | One explicit Install action | Versioned manifest, board checks, verified artifact digests and exact SDK-derived flash map |
| Provision | No manual secret-file editing | Per-device identity/credential generation or preservation, without shared private keys |
| Verify | Clear progress and result | Readback, actual booted version, touch/display, Ethernet, sign-in and updater checks |
| Recover | Use the offline bundle if web access fails | Same release checks and a tested restoration route |

The installer host needs HTTPS for browser serial access. This does not change
the panel's default local HTTP port 80. Keep Wi-Fi/Bluetooth disabled and omit
Wi-Fi provisioning from the installer.

## Implemented USB update path

The standalone guide installer uses the pinned Espressif Web Serial library.
It accepts one release from a local catalog. The engine checks the native USB
serial identity, ESP32-S3 security state and 16 MB flash, exact bootloader and
partition digests, each candidate’s RSA-PSS signature, and the current app
digest and confirmed boot state. It writes the inactive app and its boot record
and checks both by readback. It retains the confirmed app and its boot record.
The offline package serves the same UI and local assets from loopback.

The normal guide has no catalog or app bundled. For a separately approved
private test package, run:

```text
node --experimental-strip-types tools/build-usb-installer.mts <new-output-folder> <catalog.json> <signed-app.bin>
```

Catalog schema 1 fields are `board` (`YC-SM43P/395HSD`), SHA-256 hex
`bootloader` (flash 0 through 0x7fff), `partitions` (one sector at 0x8000),
`signer` (the 776-byte SBv2 RSA key record), `current` (1 to 16 approved
starting apps) and `app` (one newer signed app). Each app entry has
`release`, `size` and `sha256`. Use accepted lab readback and immutable
release artifacts to generate the catalog. Never add device identity dumps,
private keys, credentials or full-flash reads to a distributable package.

The builder emits browser assets, approval metadata, the signed app and
the offline launcher. The build does not approve an artifact or a board.
Stock conversion needs a separate checked flash map, original-image
restoration on the same board and per-device identity provisioning.

## Release acceptance before enabling Install

1. Bind supported hardware, SDK configuration, complete flash map, signed app,
   bootloader/partition artifacts and matching embedded web assets.
2. Exclude bench keys, identity/NVS dumps, private addresses and credentials
   from downloadable packages. Generate or preserve each device's own identity.
3. Verify first install, update and recovery on the exact board. Cover wrong
   hardware, occupied USB port, interrupted writes and power loss.
4. Demonstrate original-firmware backup/restoration and settings preservation.
   Do not use blanket flash erasure or eFuse changes as recovery shortcuts.
5. Check browser USB permissions, clean-machine/offline setup, clear errors and
   reconnection instructions on each supported operating system.
6. Confirm the booted version, rollback behaviour, saved profile and access
   after restart. Publish screenshots and logs only after these steps pass.

The Ethernet updater stages a signed app in PSRAM before changing flash.
Its explicit activation replaces the older fallback in the two-slot layout.
Power interruption during programming and boot/rollback remain separate
physical checks. Port 80 and default ADAR compatibility are restricted to an
isolated beta bench pending a shared-network security decision.

## Contact Trigger reference

The separate `codex/browser-usb-installer` Contact Trigger candidate now adds
a locally hosted ESP Web Tools 10.5.2 page, two explicit Waveshare board choices,
SHA-256 download checks, settings-safe split-image packaging and an unchanged
Arduino fallback. Its packages remain disabled pending actual USB qualification.
No new workflow or publication is part of that implementation.

This panel’s installer has an independent board policy and offline package.
The standard guide links to it with an empty release catalog, so it cannot
request serial permission or write flash.

Do not copy the Contact Trigger flash map or enable its stock flow here.
The panel's non-provisioned build embeds a certificate, private key and setup
identity through `ADVATEK_PROFILE_IDENTITY`. A public image must instead use
`ADVATEK_PROVISIONED_IDENTITY` with `partitions.provisioned-v2.csv` and an
individually provisioned or preserved `panel_id`. NVS and `panel_cfg` also need
explicit preservation. The current public package therefore cannot be produced
by renaming the bench application.

The browser and offline paths must share that complete release contract.
Keep stock installation and public distribution gated until original-image
backup, provisioning and restoration pass. Contact Trigger retains Arduino.
Touch Panel retains ESP-IDF and the checked prebuilt USB update workflow.

Reviewed the canonical Contact Closure Trigger checkout at commit
`614dc5c`, including its README and Arduino flashing guide. Reuse its
hardware/download table, numbered steps, visible success checks and short
troubleshooting pattern. Its Waveshare Arduino ZIPs, board settings and
partition scheme do not apply here.

The existing Touch Panel guide renderer retains attribution to the earlier
Contact Trigger source commit `37b428909523bf1570f83423e1d005cb2b6b33bc`.
The newer review does not change that code provenance.

## Official references

- **ESPHome, ESP Web Tools**, publication date not stated, accessed 14 November
  2026: [browser serial installation and manifest](https://esphome.github.io/esp-web-tools/).
- **Espressif Systems**, publication date not stated, accessed 14 November
  2026: [distributing precompiled firmware](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/flashing-firmware.html).
  Use the build's actual file/address map, not documentation example offsets.
- **Portworld**, publication date not stated:
  [YC-SM43P product reference](https://portworld-solu.com/portfolio-item/yc-sm43p-esp32-4-smart-touch-panel/).
  Supplier specifications do not establish compatibility for every variant.
