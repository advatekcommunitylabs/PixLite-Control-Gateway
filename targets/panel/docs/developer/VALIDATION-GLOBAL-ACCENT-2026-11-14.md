# Global interface accent candidate, 14 November 2026

Candidate 87 adds one saved global accent to web Display and native Admin
settings. The web colour picker accepts any six-digit RGB colour. Local Admin
offers Advatek orange, Blue, Teal, Violet and Silver, retaining a saved custom
colour as an additional choice. Preview/selection changes no controller output;
explicit Save applies the setting. Back, discard, logout and expiry retain
their existing draft-cancellation behaviour.

The accent covers interface highlights, theme-following cue borders, primary
buttons, selected tracks, dropdown selections, keyboard feedback and navigation.
Shared native styles update without destroying the screen. Primary text chooses
black or white using bounded sRGB luminance lookup; dark accent icons are
lightened for readability. Fixed cue colours, lighting RGB/W/X values, slider
handles, status meanings, artwork and logos retain their own roles. The Admin
form places Home page and Auto sleep side by side to fit Accent colour while
preserving the existing aligned action rows and rightmost Save.

## Persistence and compatibility

Profile schema 14 appends one four-byte value to the existing compact record.
Zero represents factory orange; other values encode RGB plus one, preserving
custom black. Old profiles migrate in memory to orange without a storage write.
The colour participates in the existing revision/credential-guarded profile
Save, backups, import, native settings saves and factory reset. JSON accepts
only six-digit hex; raw stored values outside the supported range are refused.

Non-default accents require a recovery image that reads schema 14. The profile
writer refuses them before writing when that compatibility is absent. Default
orange still permits the existing older recovery encodings. Web errors explain
the compatibility requirement; the local error asks for recovery firmware first.
No recovery restriction was removed or automatically bypassed.

Public GET `/api/interface-accent` exposes only the saved seven-character hex
colour, allowing sign-in to match before authentication. The browser bounds that
reply independently, ignores malformed/unsupported responses and does not send
credentials. A late response cannot overwrite an authenticated draft. Full
profile reads and all writes retain their separate authentication requirements.

## Offline verification

- Strict TypeScript, all 1,302 translation entries and 109 Node tests pass.
  New cases cover profile save/reload, backups, fixed cue preservation, invalid
  colours, older-firmware refusal and bounded unauthenticated presentation reads.
- The full protocol/storage runner passes. Production profile tests cover old
  encodings, custom Blue/black persistence, orange restoration and refusal before
  writes when recovery cannot read the new field. HTTP tests check typed accent
  parsing and the isolated public read. Existing network, credential, group,
  colour, reset and OTA checks remain intact.
- All 21 native LVGL host scenarios pass and produce 71 frames with the
  unchanged 96 KiB pool. The accent scenario covers cancelling a draft, one Save,
  blue controls, white button ink, fixed cue preservation, orange restoration,
  zero output calls and stable retained heap over 20 changes after two warm-up
  changes. The existing native logo, reset, keyboard, gesture and Colour cases
  also pass. The new Admin and Cues frames were inspected beside the preview.
- Chromium, Firefox and WebKit each pass at 390 and 1,440 pixel widths. Checks
  cover draft-only changes, explicit Save, public sign-in colour after reload,
  theme-following versus fixed cues, discard, orange restoration, translated
  French/Spanish labels, no horizontal overflow and no unexpected API requests.
  The 18 existing session-boundary cases also pass across the three engines.
- Host and installed web builds pass. The accepted installed package verifies
  at 427,590 raw bytes and 129,040 stored bytes including its manifest, within
  the unchanged 420 KiB raw and 128 KiB stored guards. The installed model-helper
  alias pass now includes the profile adapter that uses the palette helper.
- All eleven generated guide pages validate in a fresh private output directory.
  Source formatting checks pass.
- A fresh pinned ESP-IDF 5.5.1/LVGL 8.4.0 checkout builds unsigned candidate 87
  with the accepted assets. All 66 copied application files match source. Its
  app is 1,507,328 bytes, SHA-256
  `06098ed5c1f227c61af5c56c7dc03e9d1c41a761a9b28dbc58c765f5cadd76e9`.
  Existing configuration/deprecation and unused-helper warnings remain.

Superseded tests/builds and diagnostic failures are retained privately. Browser
checks caught the missing installed model-helper alias and WebKit's different
colour-input hex casing; the adapter and comparison were corrected before the
accepted run. Native checks informed the fixed luminance lookup and separated
disabled styling from enabled-primary assertions. The heap check measures
steady state after initial style/layout allocation has settled.

Private results are referenced by `.local/current-global-accent.txt`. Candidate
86 and earlier images are preserved. Hardware was reported reconnected, but no
USB, controller, ADAR or other device traffic, signing, flashing, GitHub push or
publication occurred. Actual LCD colours, touch acceptance, real reboot/power
interruption and the A4-S/E16-S release gates remain separate.

Shared-style updates follow **LVGL contributors**, v8.4.0, publication date
unstated, [Styles documentation](https://github.com/lvgl/lvgl/blob/v8.4.0/docs/overview/style.md),
checked 14 November 2026. Host rendering does not establish physical colour or
interaction performance.
