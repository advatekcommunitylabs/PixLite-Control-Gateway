# Protected actions and colour palettes

23 October 2026. Implemented in the offline browser mock only. No panel firmware, device transport or factory-reset implementation is present.

## Configure confirmation prompts

Open **Protected actions** in web configuration. Use **Confirm all scenes** or **Confirm all playlists** for a whole media type, or **Require confirmation** for colour, Pixel intensity, Aux intensity, Blank outputs or Return to Live. Enter the message operators should see, then **Save to panel**. Enabled messages need 1 to 160 characters. Text is displayed literally, including line breaks; HTML is not interpreted.

For an individual scene, playlist, Blank or Live cue, open **Panel pages**, select the cue and enable **Protect this cue with a confirmation**. Its custom message overrides the command-level message, while any per-file messages still apply. Without that override, the cue inherits its command policy. Group Blank outputs always requires confirmation, even if its command toggle is off. Enabling that toggle or a cue override customizes the mandatory prompt.

The panel or web operator sees **Are you sure?**, the custom message, the action, affected controller names, and Confirm/Cancel controls. Confirming starts one simulated action. Cancel sends nothing. Merely opening the prompt does not queue a request or alter outputs.

Confirmation captures the requested targets, media, colour or level. It expires after 30 seconds. Navigation, target changes, Save, Discard, import, preview-source changes, locking, sleeping and reset cancel it. Confirmation rechecks connectivity, media availability, microSD status, visibility, Aux output mode and busy/update gates before dispatch. An unavailable target is blocked rather than deferred until reconnection. Reload never restores a pending action.

These prompts reduce accidental operation. They grant no administrator permission and are separate from touchscreen unlocking and network administration. This is per-command, per-file and per-cue protection, not a conditional rule engine for arbitrary controller states.

## Protect individual scenes and playlists

Under **Play scenes** or **Play playlists**, expand a controller's file list. Tick only the files that need protection, edit each confirmation message, then **Save changes**. Leave the all-scenes/all-playlists toggle off when ordinary files should start without a prompt. The same file on another controller has its own rule.

Rules follow the saved controller, media type and raw filename. Friendly labels hide extensions without changing bindings. Direct panel playback, web playback and every cue mapped to that file use the same rule. A disabled per-file rule never exempts an action from an enabled global or cue policy. A cue-specific message cannot suppress a file's message.

A group request needs one confirmation if any selected member's actual file binding is protected. The prompt includes all distinct applicable messages. Confirmation retains the captured request and rechecks media, card state, visibility, connection and configuration before dispatch. Cancel sends nothing. Deleted files disappear from the editor, but their rules remain saved so restoring the same raw filename restores protection. Renaming a file requires configuring its new rule. Removing a saved controller removes its rules.

Missing microSD disables that controller's file settings with an explanation. These rules survive Save, reload and redacted backup/restore. Older backups acquire an empty file-rule map. Malformed controller/type/filename bindings or enabled messages outside 1 to 160 characters are rejected.

This guards playback starts requested through this interface. It does not inspect a playlist's contents or intercept its internal transitions, controller autoplay or commands from other applications. Protect a playlist itself if it can enter a sensitive lighting state. Enforcement on physical hardware remains unimplemented.

## Import a palette

Open **Display > Interface colour palette**. Download the JSON template, edit it, then choose **Upload palette**. The repository also includes [palette-ocean.json](../examples/palette-ocean.json).

```json
{
  "schemaVersion": 1,
  "name": "Ocean",
  "accent": "#2563EB",
  "colors": [
    { "name": "Blue", "value": "#2563EB" },
    { "name": "Teal", "value": "#0F766E" },
    { "name": "Neutral", "value": "#E8E8E8" }
  ]
}
```

Use a non-empty .json file up to 8 KiB. Names are 1 to 40 characters, with 1 to 12 uniquely named colours. The accent and colour values must be six-digit hex strings. CSS, image files and remote URLs are not accepted as colour values. Unknown JSON fields are discarded.

Import edits the draft. Choose **Draft preview** to see both surfaces, then **Save to panel** to apply it. Draft preview disables lighting actions. The palette replaces the interface accent and supplies cue swatches. It does not change selected lighting colours, RGB presets, playback, intensity, fuse/status meanings or controller output.

Cue accents can follow **Theme accent** or use a fixed palette colour. Fixed cue colours survive subsequent palette changes. Older backups treat the original orange accent as theme-following and other saved accents as fixed. Explicitly choosing the orange swatch now records a fixed orange cue. The original orange wake-button colour follows the theme; other custom wake-button colours remain fixed. Custom accent button text uses black or white for readability, and custom accent labels adjust for light/dark surfaces. This is not a full accessibility audit.

**Restore Advatek orange** stages the default palette in the draft; Save applies it. **Reset demo** restores the default orange (`#F15A2C`) and fixtures immediately after its reset confirmation. The planned hardware factory reset must also discard uploaded palettes and restore Advatek orange. Actual firmware storage, atomic reset and power-loss behaviour still need implementation and hardware validation.

Palette and non-secret confirmation settings are included in redacted backups and local browser persistence. No command is sent by palette editing, import, Save or reset.

![Offline palette configuration and panel confirmation](assets/mock-protection-palette.png)

The screenshot shows fixture controls only. No lighting command was sent.

## Verification

The original palette checkpoint had 39 model checks, including policy inheritance, message validation, palette bounds, readable accent colours and backup migration. The [protection/palette browser suite](../tests/mock-protection-palette-evaluate.js) contributes 31 interaction checks and [five reload checks](../tests/mock-protection-palette-reload-evaluate.js) to that checkpoint's 324-check browser total. They use disposable fixture state, not hardware. A separate 390 px layout check with twelve 40-character swatch names confirms that the palette stays inside its card; the panel retains its logical 480 px coordinate system.

## Settings applicability

Protected actions and command Visibility grey out unavailable settings with a short explanation. Aux policies require at least one configured Aux 1 output. If every Aux 1 is an input, the explanation says so; disabled or unknown ports receive the generic no-output explanation. The global policy remains available for capable controllers in a mixed setup. Output actions still require every selected target to support the requested output.

Scene and playlist policies require an inserted microSD and matching media on at least one configured controller. Unknown card state, missing cards and empty catalogues remain distinct. Unknown pixel layouts disable colour-policy editing. Offline status alone does not invalidate cached configuration capability. Hiding a command never prevents its visibility from being restored.

Irrelevant fields retain their existing values and become editable again when applicable. Confirmation wording is greyed out until Require confirmation is enabled. Input handlers also reject unavailable policy edits. W/X role mapping is disabled for non-RGBWX pixel types, with a short explanation, while retaining the saved assignment. No availability or policy change dispatches an output action.

The disposable `tests/mock-applicability-evaluate.js` exercises 18 cases on the real SPA with a separate Simulator window. The embedded SPA evaluator adds four applicability/style checks without host-only APIs.

The per-file revision passes 54 model tests and 200 targeted browser checks: 89 core, 36 existing protection/palette and reload, 26 per-file and reload, 18 applicability and 31 actual embedded SPA checks. These include controller-specific matching, cue/group inheritance, cancellation, deletion revalidation, persistence and compacted-build playback prompts. Unrelated suites were not rerun.

The current audit accepts bounded valid controller-provided filenames independently of the sample catalogue. Restoring settings does not prove a file exists; playback still requires a complete current catalogue match and inserted microSD. Unknown controllers, malformed names and oversized rule sets remain rejected.

## Installed global accent candidate, 14 November 2026

Candidate 87 implements a single saved global accent through web Display and
native Admin settings. It is distinct from the prototype's multi-swatch JSON
palette import, which remains outside the installed profile. The new setting
is backed up with profile schema 14 and clears with native factory reset.
Existing profiles default to orange, fixed cue accents remain fixed, and no
lighting command results from previewing or saving an accent. See
[offline verification](developer/VALIDATION-GLOBAL-ACCENT-2026-11-14.md).
