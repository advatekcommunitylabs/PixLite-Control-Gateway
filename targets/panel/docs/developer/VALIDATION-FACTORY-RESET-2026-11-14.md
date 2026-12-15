# Native factory reset candidate, 14 November 2026

Candidate 85 adds **Admin settings > Factory reset** to the physical
touchscreen firmware. It is built offline, not signed for installation or
flashed. Hardware is disconnected. The installed release remains separate.

## Behaviour

The authenticated Admin screen places Factory reset beside Configure cues.
A warning, acknowledgement and fresh 30-second confirmation precede any write.
Cancel, timeout, changed credentials/profile, pending boot and busy mutations
cannot start reset. Cancel retains the existing settings and display draft.

Confirmation reserves the shared mutation owner, invalidates administrator
sessions and persists one versioned reset request. No settings are erased in
the running application. On restart, before profile/auth/network services,
that request clears only the five application-owned namespaces: canonical and
legacy profile, credentials, Ethernet settings and ADAR policy. It verifies
they are empty before removing the request. This is a logical settings reset,
not a secure whole-flash wipe or restoration of supplier firmware.

Local Admin returns to 000000, web access to the hardware-MAC default and the
operator lock to its initial state. Firmware, boot selection, device identity,
filesystem and unrelated NVS namespaces remain untouched. No PixLite command
is part of the reset. Interrupted work resumes the same retained intent;
malformed intent or storage errors stop startup before network services.

## Offline evidence

- All 19 native LVGL host scenarios pass, producing 66 frames with the existing
  96 KiB pool. New frames cover entry, warning, confirmation, uncertain request
  and recovery hold. Entry/confirmation captures were visually inspected.
- Native cases cover authentication, acknowledgement, cancellation, repeated
  open/close heap retention, expiry, changed revision/generation, busy ownership,
  consumed confirmation, one restart, error holds and zero output calls.
- The production reset module passes 94 injected storage-failure outcomes,
  pre/post-commit uncertainty, simulated restart/resumption, wrong partition,
  trial boot, malformed intent and nonempty readback. Namespace sentinels and
  the whitelist prevent unrelated-store deletion in these fixtures.
- The full protocol/storage runner passes. Production authentication tests
  confirm stale-generation refusal and session quiescence even when preparation
  fails, without replacing the persisted credentials before restart.
- Strict TypeScript, 1,282-message catalog checks and all 102 Node tests pass.
- The unchanged embedded asset package verifies at 429,916 raw and 128,903
  stored bytes, within the existing limits.
- A fresh pinned ESP-IDF 5.5.1 SDK checkout builds candidate 85 successfully.
  Its unsigned app is 1,507,328 bytes. Effective SDK settings match release 84;
  copied application inputs match the current source. No partition-map change.

The first reset host run printed success but returned the final printf count
under TinyCC; an explicit zero main return corrected that fixture. The first
SDK launch selected an unrelated Python and stopped before compilation. Using
the existing pinned ESP-IDF Python completed the build. Both logs are retained.

Private results and frames are referenced by `.local/current-factory-reset.txt`.
Physical reset/reboot, real power interruption and preserved device-identity
readback remain acceptance gates. No hardware, controller, ADAR or USB traffic,
firmware installation, GitHub push or publication was performed.

Storage API semantics follow **Espressif Systems**, publication date unstated,
[ESP-IDF 5.5 NVS documentation](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/storage/nvs_flash.html),
checked 14 November 2026. Namespace erasure and commit/readback do not establish
physical power-interruption qualification.
