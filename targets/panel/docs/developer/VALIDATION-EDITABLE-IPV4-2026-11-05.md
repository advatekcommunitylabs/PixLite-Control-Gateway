# Editable native IPv4 candidate

The native Network screen now edits IPv4 address, subnet mask, gateway and DNS independently of the retained HTTPS identity. Automatic addressing remains the default. An automatic-to-static draft prefills from a valid current Ethernet interface observation; if none is available, required fields remain blank. Editing never applies or persists settings. Apply requires the shared administrator session, a stable saved-profile revision, a network lease excluding other mutations, valid IPv4 fields and no collision with saved controller addresses.

The original 120-second trial remains. Keep requires fresh authorization and actual interface readback before the credential-guarded durable write. Timeout, session expiry and sign-out restore the prior confirmed settings. Uncertain persistence retains the existing recovery hold. The browser's saved-network readback no longer depends on the legacy certificate address; its network editor remains read-only.

NET version 2 uses the same 24-byte record and original namespace/key. The new reader also accepts valid NET version 1 records. A changed explicit Save writes version 2; a no-op does not migrate the record. Pending trial firmware refuses network writes before app acceptance. Storage contract 2 distinguishes this ABI from the old certificate-bound reader. The firmware updater and offline preflight reject contracts 0 and 1. The physical partition table, bootloader and initial OTA metadata remain byte-identical to release 49. Initial installation over an older candidate requires reviewed wired migration, preserved settings and the verified backup procedure.

## Local verification

- Strict TypeScript, all 907 catalogue entries and 86 unit tests passed.
- Production C host fixtures passed IPv4 validation, trial authorization, deadline expiry, readback, rollback, saved-record validation, NET v1 loading, NET v2 writing, trial-boot refusal and uncertain storage. The Ethernet adapter's draft observation reads without restarting DHCP or applying settings.
- The complete native LVGL host runner passed. Its Network route edits and saves a different address from the legacy certificate, refuses a saved-controller conflict without applying it, requires link readback for Keep, restores on expiry and sign-out, and restores the saved address at startup without another write. All four fields fit the fixed screen with 44-pixel targets. Rendered editor, keypad and confirmation frames were inspected locally.
- The HTTP host fixture reads saved Ethernet settings independently of certificate-origin parsing. Host/Origin and mutation admission tests still pass.
- ESP-IDF 5.5.1 built release 50. The compiled descriptor contains storage contract 2 and profile support through schema 11. Production admission fixtures accepted the built image's prefix and refused older storage contracts. Testing that positive path exposed the fixture's release-2-only assertion; the fixture now checks the actual expected release.
- Offline signature fixtures accepted the trusted built image and rejected a wrong key, corruption, truncation, board/schema/release mismatch and both other supported storage contracts. Their generated keys and images were temporary local fixtures. No browser JavaScript or offline mock implementation changed.

## Physical acceptance remains open

This candidate has not been flashed. The installed panel remains the older HTTPS build. Native static address-conflict detection beyond saved controller addresses is still missing, so no claim of RFC 5227 probing is made. Real address changes, DHCP/AutoIP transitions, reboot persistence, ADAR rediscovery, rollback and wired recovery still require the isolated bench. Ordinary Assistant discovery still requires the panel's allocated identity. The final LCD calibration and brightness/update persistence gates remain open.
