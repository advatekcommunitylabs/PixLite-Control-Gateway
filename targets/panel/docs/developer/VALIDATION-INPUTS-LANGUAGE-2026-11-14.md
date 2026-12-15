# Native inputs and language, 14 November 2026

Unsigned candidate 88 follows local commit `540fbfc`. It is not installed.
Hardware testing, flashing, controller access and push remain on hold.

## Implemented

- Shared 480 by 246 text-keyboard footprint and common input-sheet geometry.
  IPv4 uses an explicit 1-to-9 numeric order, decimal point, backspace,
  cancel and confirm. PIN pads use the same neutral keys, backspace symbol
  and primary confirmation role. Their four-row layout remains distinct
  from the five-row IPv4 keyboard because their available actions differ.
- Left-aligned headings, labels, editable text and explanatory messages;
  centred button captions, PIN masks and numeric values. Deliberately
  centred setup branding and wake content remain exceptions.
- Authenticated Admin settings > Language, with English (US), French (Beta)
  and Spanish (Beta), one selected row and explicit Save/Cancel. A changed
  session, stale profile or incompatible recovery firmware refuses the write.
- Bounded native translation bindings and Latin glyph supplements from the
  existing licensed Montserrat font. User labels, filenames, addresses,
  custom confirmation content and protocol identifiers remain unchanged.
- Panel preview follows the saved panel language while the installed web
  workspace retains its browser preference. Separate output-control views
  keep their own rendering locale. Browser settings saves preserve the
  panel's language; backups retain it without credentials.
- A visible Add cue control in the native editor header. The existing path
  still selects a scene/playlist from a verified saved controller catalogue,
  stages a label/action and saves explicitly. Removal requires confirmation
  and removes only the panel mapping. A full page disables Add cue.

Profile schema 15 adds one validated 32-bit language field. Legacy records
acquire English in memory. Saving a non-default language requires schema-15
recovery support. Existing profile/revision, authentication, output,
confirmation and protocol boundaries remain in force.

## Offline verification

Evidence pointer: `.local/current-inputs-language.txt`. Earlier artifacts and
images are retained. Accepted native output is `native-final-accepted`;
`input-language-review.png` reviews the matching input, Admin and editor layout.

- All 23 native LVGL scenarios pass, producing 77 actual 480 by 480 frames.
  Language tests cover authenticated selection, Cancel, Save, French/Spanish
  persistence, a French boot and Spanish Save with all 16 controllers,
  accented glyphs, stable repeated switching, stale credentials and zero output
  from these settings interactions. Existing cue tests cover creation,
  playlist/scene selection, full-page refusal, confirmed removal and adjacent
  binding preservation. Existing explicit fake-output tests retain their scope.
- Strict TypeScript, 111 Node tests and all 1,302 shared catalog keys pass.
  Native export contains 1,523 source messages and checks printf placeholders.
- The new native-language browser flow passes Chromium, Firefox and WebKit at
  390 and 1440 pixels. It checks panel/browser language independence, saved
  language preservation, separate web/preview Colour labels and no unexpected
  requests. The existing localization matrix passes all 12 engine/width/setup
  combinations, three languages and twelve routes per combination.
- The protocol/storage runner passes, including real C JSON language decoding,
  malformed language refusal, legacy records, persistence and recovery gating.
  The maximum schema-15 record is 62,440 bytes. The pinned SDK NVS generator and
  reader round-trip it plus replacement space in the existing 256 KiB partition;
  all seven original partition entries remain unchanged.
- Fresh private host and installed web builds pass. The installed package has
  428,397 raw bytes and 129,312 stored bytes including its manifest. The existing
  420 KiB raw and 128 KiB stored guards remain unchanged. Only 1,683 raw bytes
  remain, so further additions need deliberate size review.
- The 96 KiB LVGL pool and 97,200-byte wheel buffer remain unchanged. The maximum
  catalogue fixture reports 9,608 free bytes and an 8,936-byte largest block.
  Mode-editor minimum free space is 10,040 bytes in both repeated batches;
  Colour-editor minima are 9,856 and 9,864 bytes. These are host observations.
- The ESP-IDF 5.5.1 unsigned candidate builds. Application size: 1,703,936 bytes.
  SHA-256: `66b23f361ebfbd5aa47ba6235a1244cc938a893d4ec5fb12e07e3e52a83faec9`.
  The pre-existing unused `open_media` and unknown SDK Kconfig-symbol warnings
  remain; the build does not add a warning suppression.

The localization test's old intensity button expectation was corrected to the
existing Refresh icon inside its dialog. It retains the translated name and
layout checks rather than removing them.

## Pending acceptance

Native French/Spanish remain editorial Beta translations, with unknown messages
falling back to English. QWERTY layout and existing ASCII input validation remain
unchanged. Physical keyboard interaction, native-speaker review, display fit,
font appearance, persisted language across actual reboot and compatible recovery
installation remain separate checks. No new hardware readback, output,
flashing, ADAR, controller or release qualification is claimed.

OSC is only assessed in the separate [input proposal](OSC-INPUT-PROPOSAL-2026-11-14.md).
No OSC listener or remote output path is implemented in this candidate.
