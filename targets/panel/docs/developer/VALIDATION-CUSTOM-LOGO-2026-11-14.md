# Custom logo candidate, 14 November 2026

Candidate 86 adds a separately stored customer logo in two locations: above
web sign-in and in the native touchscreen Cues header. The installed browser
preview uses the same Cues logo. The web workspace header, setup, startup,
wake screen and other pages retain Advatek branding. No controller output,
profile schema, public controller API or partition-map change is involved.
This unsigned candidate is not installed. Hardware work and pushing remain held.

## Limits and storage

- Static PNG or WebP only, at most 240 by 64 pixels and 32 KiB of source data.
  PNG chunk CRCs, RIFF bounds, canvas/bitstream dimensions and animation markers
  are checked before browser decoding. The browser must then decode the actual
  image at those same dimensions. SVG, JPEG, animated and corrupt inputs fail.
- Pixels convert to RGB565 plus independent alpha in a versioned RLE record,
  capped at 16 KiB including its 16-byte header. Fine detail can exceed this
  second limit even when a compressed source file is small. The preview uses
  these converted pixels, with no metadata or original image file retained.
- The native image fits the existing 144 by 29 pixel header area without
  stretching. One decoded PSRAM buffer is bounded at 46,080 bytes, reused for
  updates and freed on removal. The 96 KiB LVGL pool remains unchanged.
- Save logo is separate from profile Save changes. Configuration exports
  exclude the logo. Restore Advatek logo requires Save logo. The independent
  `panel_cfg/advatek_logo` store uses expected revisions and commit/readback;
  uncertain writes quarantine the store until reboot. Removal retains an
  incremented revision. Factory reset now clears this sixth owned namespace.
- `GET /api/web-logo` intentionally exposes only this public sign-in artwork.
  PUT requires web authentication, current numeric Host/Origin, profile and
  logo revisions, a bounded binary body and the existing mutation owner.
  Credential/profile changes or late completion cannot report a confirmed save.
  HTTP still does not encrypt panel credentials.

## Offline verification

- Strict TypeScript, all 1,298 catalog entries and 107 Node tests pass. Logo
  cases cover PNG/WebP container bounds, lossy/lossless/extended WebP headers,
  animation refusal, CRCs, malformed runs, geometry, independent alpha,
  converted-size refusal and bounded authenticated transport/readback.
- The full protocol/storage runner passes, including the actual logo store
  and codec. Cases retain stale-revision refusal, trial-boot refusal, four
  uncertain-write outcomes, quarantine, simulated reboot, removal and corrupt
  stored-data refusal. Factory reset now passes 106 injected failure outcomes,
  retaining unrelated-store sentinels and boot-time recovery.
- All 20 native LVGL host scenarios pass with the unchanged pool and produce
  69 frames. Added Cues cases check shared browser/native RGB565-alpha fixture
  pixels, header geometry, repeated updates, removal and zero output calls.
  Default/custom native frames and browser login/Cues captures were inspected.
- Chromium, Firefox and WebKit each pass at 390 and 1,440 pixel viewports.
  Actual browser-generated PNG and WebP uploads save and reload; invalid files
  do not write. The tests check unchanged workspace branding, logo removal,
  conflict holds, explicit reload, public sign-in artwork, no unexpected API
  requests and retention of a partially typed code during a delayed logo read.
  French and Spanish Display copy has no English limit-string fallback or
  horizontal overflow in these six browser/viewport cases.
- All 18 existing session-boundary cases pass across the three browsers,
  covering logout, expiry and pagehide with configured/unconfigured profiles.
  Existing installed fixtures now admit only the additional public default-logo
  GET; their unrelated-request and mutation assertions remain intact.
- Host and installed web builds pass. The installed package verifies at
  424,965 raw bytes and 128,379 stored bytes including its manifest, within
  the existing 420 KiB raw and 128 KiB stored guards. Unreachable local-only
  mock forms are excluded from the installed build to retain those limits.
- All eleven generated guide pages pass local validation in a fresh private
  output directory. Source formatting checks pass.
- A fresh pinned ESP-IDF 5.5.1/LVGL 8.4.0 checkout builds unsigned candidate 86
  successfully with the accepted embedded assets. All 65 copied application
  files match the source. The app is 1,507,328 bytes, leaving 71% of its slot
  free. SHA-256: `b2bd33f75c92c5ccb0ee80dae6bbb51898abb85fbf38a541aab132b1686c6cf9`.
  Existing SDK deprecation/configuration and unused-helper warnings remain.

The first browser run caught a blob-image CSP refusal; conversion now uses a
bounded data URL without broadening CSP. An added native container affected
existing alignment tests; the implementation now reuses the original image
object. A wrong-origin negative caught the omitted PUT origin check, which was
added before acceptance. One Firefox reload exceeded the test's 10-second
navigation timeout during the concurrent SDK build. Its navigation allowance
is now 30 seconds; all assertions remain and the accepted six-case run passes.
Failed and superseded runs remain alongside the accepted results.

Private logs, frames and verification are referenced by
`.local/current-custom-logo.txt`. Earlier images and candidate 85 are preserved.
No device, USB, controller or ADAR traffic, reset, signing, flashing, GitHub push
or publication occurred. Real storage power interruption, physical logo
appearance, touch acceptance and the A4-S/E16-S gates remain separate.

## Format references

Google, publication date unstated, [WebP Container Specification](https://developers.google.com/speed/webp/docs/riff_container)
and [WebP Lossless Bitstream Specification](https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification),
checked 14 November 2026. These define RIFF/chunk bounds, still-image headers,
dimensions, alpha and animation markers. The browser performs pixel decoding.

W3C PNG Working Group, 24 June 2025,
[Portable Network Graphics, Third Edition](https://www.w3.org/TR/png-3/),
defines PNG signatures, IHDR dimensions, chunk CRCs and animation chunks.
