# Release 81 USB installation, 12 November 2026

Status: installed and marked valid, with a separate USB readback and two successful serial-observed boots. Physical appearance and navigation acceptance remain pending user feedback. No PixLite or ADAR test was performed.

## Authority and isolation

After confirming that controller tests were still running, the user explicitly allowed panel flashing while prohibiting PixLite use. The user then confirmed the panel was USB-only after disconnecting its Ethernet cable. This narrowed authorization superseded the earlier controller-handoff hold for the panel's USB installation only. Controller access, network discovery, Assistant/ADAR checks and GitHub publication remain deferred.

USB isolation matters because the installed firmware can automatically read saved controllers after boot. No firmware transport restriction, saved controller deletion or credential change was used to suppress those reads. Ethernet must remain disconnected while the controller tests retain their resources.

The latest UI image, release 81, was installed directly over the verified release 70 baseline. The previously planned candidate 80 network/ADAR sequence was deferred under this USB-only scope. Exact candidate 80 remains unmodified and uninstalled; no candidate 80 or ADAR hardware pass is inferred. Release 81's signature and board/profile/storage contract also pass the existing validator for a direct release 70 predecessor.

## Image and write bounds

The [separately built release 81](VALIDATION-UI-SUCCESSOR81-2026-11-12.md) has signed SHA-256 `ce25f8bac92ac67ad6011fdb425cdc1bb238a1782ecb0982ae90e81697689019`, 1,445,888 bytes. Its compiled overlay matches the retained 56 source inputs.

Before any write, the USB helper matched the known panel's ESP32-S3 identity, silicon revision, flash capacity and unchanged security state. The active release 70 image, old inactive release 69 image, retained bootloader, partition table and identity bytes matched their existing archives. OTA metadata matched the previous release 70 verification. Current NVS, saved profile and OTA bytes were retained privately.

Only two ranges were written:

| Range | Bytes | Purpose |
| --- | --- | --- |
| `0x20000` | 1,445,888 | Signed release 81 in inactive `ota_0` |
| `0xF000` | 4,096 | New OTA selection page, published only after application readback matched |

Release 70 in `ota_1`, its selection page, the bootloader, partition table, identity, NVS, profile and storage were preserved. There was no full-device erase, partition migration, key provisioning or eFuse write. The helper used a 300-second original logical budget, verified each written range and made no retry of the installation.

## Actual results

- Installation completed normally in 79.219 seconds. The signed application matched flash readback before the OTA page was published.
- The first serial-observed boot loaded `ota_0`, reported the display frame ready and pointer input registered, started the local web server and accepted the trial image. No startup fault was observed.
- The saved profile remained revision 14 with 90% brightness. These are current retained settings, not a reset to historical values.
- A separate USB verification completed normally in 53.641 seconds without invoking a firmware write. It read OTA sequence 23 as valid while preserving the previous valid sequence 22 fallback.
- Release 81 and the retained release 70 image matched flash readback. NVS and saved-profile bytes remained identical after boot. Retained identity, bootloader, partition table and storage checks passed.
- A second reset booted the same application with display-ready and pointer-registration evidence and no detected startup fault. Serial handles were closed and both tool processes returned exit 0.
- No PC PixLite request, ADAR request, browser-to-panel network operation or controller mutation occurred. The panel remained isolated by the user-confirmed disconnected Ethernet cable.

Private install/verification results, source helper, retained bytes, boot logs and evidence hashes are referenced by `.local/current-usb-ui81.txt`. The aggregate `USB-RESULT.json` keeps the installed-state evidence separate from the earlier build-only report. Credentials, identity material and raw captures remain untracked.

## Remaining acceptance

Serial pointer registration does not prove physical touch behavior or visual quality. The user has been asked to inspect the new display and open More then Cues using the bottom navigation. Physical colour calibration, native localization, smoothness and the broader panel UI acceptance remain open.

Reconnect Ethernet and diagnose readback/discovery only after the controller handoff. Assistant/ADAR visibility and IP changes, A4-S/E16-S playback, restoration and cleanup remain separate gates before the requested GitHub push. Nothing was pushed during this installation.
