# Native settings and colour successor

Status: private candidate 95. Hardware is disconnected. Release 93 remains
installed; no USB, Ethernet, controller, ADAR, flash or publication operation
was performed for this successor.

Code SHA-256: `567200d433bcb7c5d260d82783e9631626c051fcdf799137c3c66285e46ea948`.

## Changes

- Display settings contains brightness, Home page, Auto sleep and Accent colour.
  Other administration actions use a separate, aligned menu with the existing
  licensed chevron. Save stays at the right. Navigation stays neutral.
- Accent selection previews the chosen theme, including readable primary-button
  text. Back restores the saved theme. Language changes preserve the display
  draft. A refused display save re-enables editing instead of leaving fields
  disabled. Existing revision, credential and storage-write checks remain.
- The Colour page has three web-configured RGB presets, defaulting to red,
  green and blue. Selecting one preserves W/X and never sends output. Apply
  colour and Return to Live have temporary pressed feedback.
- The native IP editor and host preview use four bounded decimal octets.
  Invalid, incomplete and zero-padded input is refused. Existing subnet,
  gateway, DNS, conflict, Apply and Keep checks remain.
- Supported-save comparison now ignores object key order while preserving
  array order and refusing unsupported changes. Installed assets omit demo
  telemetry generators; the host Simulator retains them.

## Offline evidence

Private evidence: `.local/colour-presets-20261115`.

- Strict TypeScript, shared catalogs and 118 Node tests passed.
- Native LVGL core and 25 additional scenarios passed in the existing 96 KiB
  pool, including rendered settings, octet entry, preset independence, held
  button feedback, refused saves, draft preservation, authentication expiry,
  repeated menu visits and language changes. The maximum-catalogue power view
  retained 4,496 free bytes before drawing. No pool or asset limit was raised.
- The focused host browser checks passed in Chromium, Firefox and WebKit:
  86 core, 33 colour, 31 protection, five reload and 28 network checks per engine.
- The 23-program installed matrix retained identical before/after source
  digests. Nineteen programs passed; four timed out in browser interaction or
  diagnostic capture. All four passed on isolated reruns against the unchanged
  packaged assets. The failed matrix remains retained as failed, rather than
  being relabelled complete. Final native-only refinements were tested separately.
- Installed assets passed unchanged limits: 427,915 raw bytes and 131,043 stored
  bytes including the manifest, below the 420 KiB and 128 KiB guards. Stored
  headroom is only 29 bytes; further web additions need another footprint review.
- Candidates 94 and 95 passed the compiled-image protocol, profile migration,
  storage, signed-image rejection and release preflight checks. Both signed
  images are 1,773,568 bytes and remain private. Candidate 95 adds the final
  native administration refinement. All 85 SDK application source pins matched
  the source used for the final checks. The native suite retained 128 frames.

Rendering is evidence of native layout, not physical LCD, touch, Ethernet,
controller response, output or recovery qualification. The full release suite
and physical publication gates remain open.

## Installation and persistence

Presets extend the internal profile to schema 16. Older profiles receive RGB
defaults without a startup write. Custom presets may only be saved when both
application slots support schema 16. The write ceiling remains enforced.
The intended service sequence is increasing candidates 94 then 95, with normal
boot confirmation and preservation readback after each. Neither is installed.
Release 93 and earlier images and evidence are preserved.

Physical acceptance still needs an identified, connected panel, save/reboot
readback, touch review and the outstanding recovery, network and A4-S/E16-S
release gates. Browser USB installation and public visibility remain disabled.
