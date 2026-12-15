# UI successor 81 firmware build, 12 November 2026

Status: built, signed and verified offline. Not installed. The earlier controller-test handoff condition remains open. No USB, panel, controller, Assistant or ADAR access occurred in this build scope.

Subsequent status: [release 81 was installed over USB](VALIDATION-USB-RELEASE81-2026-11-12.md) under the user's later panel-only authorization and confirmed Ethernet isolation. The build-only scope above remains historical; controller and ADAR qualification are still pending.

## Build and image

The user requested flashing once ready. A separate clean Portworld SDK worktree at `c185ad79636da9c041f95e51bf328103464465b2` received the current 56-file application overlay. The original prepared candidate 80 SDK was preserved. ESP-IDF 5.5.1 completed the ESP32-S3 build using the same effective SDK configuration as candidate 80, including the 96 KiB LVGL pool, PSRAM XiP, signed application verification, rollback and Ethernet-only policy. The partition-table binary is identical to the original prepared build.

The embedded web assets are the preserved package exercised in the [offline validation](VALIDATION-NATIVE-MEDIA-UI-2026-11-12.md). The first build exposed a build-system assumption that the source generators must live two directories above the asset directory. `ADVATEK_UI_SOURCE_DIR` now allows an explicit generator source root while retaining the previous default. All SVG inputs also participate in artwork rebuild detection. The subsequent complete firmware build exercised the separate asset/source paths successfully. No application logic changed after the recorded offline UI checks.

The externally signed image is release 81, board contract YC-SM43P/395HSD, profile schema 13 and storage layout 2. Its signature, ESP32-S3 payload checksum/digest, board/revision contract, release ordering and slot bound passed the existing `verify_release.py` preflight with intended predecessor 80.

| Artifact | Result |
| --- | --- |
| Signed image bytes | 1,445,888 |
| Signed image SHA-256 | `ce25f8bac92ac67ad6011fdb425cdc1bb238a1782ecb0982ae90e81697689019` |
| Overlay source readback | All 56 compiled SDK files equal the current overlay and retained source copies |
| SDK configuration differences from 80 | None |
| Existing partition map | Unchanged |
| USB access and firmware writes | Zero |

The build retains three warnings: an existing unused HTTPS Kconfig default, the pinned supplier touch driver's deprecated coordinate API, and an unused native media callback. This is not a warning-free production build. Physical behavior and long-term stability remain separate gates.

Private build logs, map, effective configuration, source copies, image contract and signed image are referenced by `.local/current-ui-successor-firmware.txt`. No keys or device configuration were copied into tracked files.

## Preserved candidate and installation hold

Exact candidate 80 passed a fresh signature/image-contract check. Its signed SHA-256 remains `ff4aa8f909a1995f08affd74963fd30f1eacdb8c11319c07df2429922d4bbf99`. All 55 native inputs still match both its source archive and original prepared SDK.

The controller-test status reports a stop at its disk reserve limit and restoration of the controllers and desktop settings. That report does not establish the explicit bench handoff required by the user's earlier instruction. Handoff confirmation has been requested directly from the user. No coordinator message was sent and no release was inferred from an idle chat or elapsed time.

The retained order is handoff, missing-readback diagnosis, exact candidate 80 installation, Assistant/ADAR visibility check, then separate installation and physical qualification of successor 81. Before any write, recheck the connected board identity, active slot, retained fallback, identity/storage ranges and the current image contract. A successful build does not authorize blindly running the full-flash command printed by ESP-IDF.

Native localization, physical LCD colour/brightness calibration, gesture smoothness, readback behavior and A4-S/E16-S gates remain open. No firmware was flashed and nothing was pushed to GitHub.
