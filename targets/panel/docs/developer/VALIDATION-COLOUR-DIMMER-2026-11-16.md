# RGB dimmer and full-precision Colour

Status: private offline candidate. Releases 96 and 97 are built and signed, but
not installed. Release 95 and its retained source and images are unchanged.

## Behavior

RGB level is a normalized virtual dimmer over the selected RGB base values.
Repeated fades to zero and back no longer derive hue from quantized output.
W and X remain independent, including their explicit saved warm/cold assignment.
Navigation, resolution changes, channel edits, presets and the dimmer send no
output. Apply and its captured confirmation remain required.

Fine tune selects 8-bit (0 to 255) or 16-bit (0 to 65535) values. Numeric entry
provides precision beyond slider width; invalid entries cannot be applied.
The native numeric editor uses the shared keypad. The installed browser and
panel preview provide matching numeric fields and ranges. The dimmer shows a
percentage and retains 16-bit normalized precision internally.

Presets and browser hex entry remain 8-bit RGB, expanded by 257 in 16-bit mode.
Changing resolution explicitly rounds values to the chosen range. Moving the
dimmer never rounds or overwrites the bases. The legacy offline Simulator's
colour model remains 8-bit; installed controls use the new implementation.

## Protocol and persistence

Advatek Lighting, PixLite Mk3 API v1.9, V20260617 (17 June 2026), Table 46,
printed page 79, defines colorRes as 8Bit or 16Bit for colour playback arrays.
This parameter is independent of the Operator palette resolution. The picker
therefore offers an explicit selector rather than inferring precision from
operIf.colorRes or a product name. Controller identity, layout and access are
still revalidated before dispatch.

Schema 17 retains RGB/W/X bases, resolution and normalized RGB level. Old
8-bit cues load at full dimmer without a startup rewrite. Schema 11 through 16
colour records pass read-only migration checks. Non-default dimmer or 16-bit
cue saves are refused while a schema-16 recovery image remains. Installation
must validate release 96, then release 97 with 96 as the compatible fallback,
before enabling those persistent edits. Neither upgrade clears settings.

## Offline evidence

- 120 Node tests, strict TypeScript and English/French/Spanish catalog checks.
- Native protocol, profile, web-boundary, authentication and OTA host checks.
- RGB, RGBW and RGBWX serializer/readback vectors in both resolutions, with
  1,025 normalized levels per combination and unchanged W/X and base values.
- Core native run plus 25 scenarios, 131 actual LVGL frames and a fixed
  98,304-byte pool. The full-roster Colour keypad renders with 6,904 bytes free (5,880 largest block).
- Maximum schema-17 profile is 63,028 bytes. The pinned SDK NVS generator and
  reader round-trip profile and replacement space in the existing 256 KiB
  profile partition, with all earlier partition entries unchanged.
- Installed Colour controls and 16-bit saved-cue reload checks pass Chromium,
  Firefox and WebKit at widths 1440 and 390. Requests are intercepted fixtures.
- Signed-image tests reject wrong keys, corruption, truncation, incompatible
  boards/schemas/storage and non-increasing releases. Actual signed images
  pass the retained trusted-public-key preflight.
- All 86 SDK application inputs match the source pins; all 85 release-95
  inputs were retained separately before the update.

The installed package uses 426,170 raw bytes and 130,442 embedded bytes with
its manifest, within the existing 420 KiB raw and 128 KiB embedded guards.
Host build and asset validation also pass.

The complete 23-program installed fixture matrix passed with identical source
before and after the run. Two final refinements then retained a saved colour
while its layout was loading and allowed Return to Live with invalid colour
entry. The native and focused Colour/cue checks were repeated for that final
delta. This is not a second full 23-program run on the final byte hash. Raw
attempts and failed intermediate invocations remain private and unchanged.

## Physical acceptance

Windows did not detect a panel serial port during this work. No USB flashing,
controller requests, ADAR traffic, live output or GitHub push occurred.
Native/browser frames do not establish LCD colour, touch smoothness, installed
persistence or A4-S/E16-S playback and restoration. Those release gates remain
open. Publication and the public USB installer remain disabled.

## Source and signed images

Code SHA-256: `32e877ce8a42701c17c86bf3a7edaa5aef73434af4bf09262a6e02558030a58e`.

Release 96: `0799b31e646aea2387699477304ccb6b91131b06773588ccd0f5d8e0d5d5caf1` (1,773,568 bytes).

Release 97: `a3cb7768d8430181e96e76e8e5f2f0df210cae09e8fe4ea0a9f91f3d5323bea8` (1,773,568 bytes).
