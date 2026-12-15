# Interface languages

The offline web SPA and virtual touchscreen share `display.language`: `en-US` (default), `fr` (Beta) or `es` (Beta). Older configurations acquire English (US); factory reset restores it. Backups retain the language without including credentials.

The SPA header offers a language picker with SVG country flags and autonyms (English (US), Français, Español). It remains available at sign-in. A signed-out selection changes the current browser view only. An authenticated selection saves the shared web and touchscreen language immediately, preserving unrelated draft fields. If another saved profile is waiting for review, or a save, network change or update is in progress, the header can change the view language without overwriting that operation; a translated notice explains that the shared preference was not saved. This is a specific immediate preference, not a general Save of the draft.

On the virtual touchscreen, open More > Admin settings and enter the shared administrator passcode, then choose Language. The language list can scroll. It allows one selection and shows a tick beside the active language. Other fixed-screen scrolling restrictions remain in force. The operator unlock code does not grant administrator access.

Language loading revalidates the administrator session and saved revision before a shared write. Changing language cancels pending action confirmations and sends no lighting command. Controller names, page and cue labels, raw media filenames, IP addresses and custom confirmation text retain their original values. These are user or controller content, not translated interface messages.

## Installed device workspace

The installed web header language is a browser preference for the current origin, retained through sign-in and reload. It does not write a device profile, increment the device revision, or change credentials, saved names, media filenames or output state. Candidate 88 adds authenticated native **Admin settings > Language**, with English (US), French (Beta) and Spanish (Beta). Select one language and press Save; Cancel leaves the saved choice unchanged. The panel preview follows the saved panel language independently of the browser workspace. Legacy profiles default to English. Non-default native languages require schema-15-compatible recovery firmware before a save is allowed. This candidate is uninstalled; physical language and keyboard acceptance remains pending.

Installed overview, controller and group editors, cue bindings, output controls, network/ADAR forms, backup, firmware status, diagnostics and application-owned errors now use catalog messages. Sidebar labels wrap left-aligned beside fixed-size icons. Percentages follow the selected locale. English-looking product names, protocol identifiers, user content and raw file names remain unchanged.

The embedded build uses build-local message IDs and removes unreachable entries after tree shaking. It retains dynamic message patterns, static HTML and application-owned wire errors. Canonical errors remain English internally and translate at display time. Catalog values, static HTML and native HTTP-source changes participate in asset cache identity. This keeps the existing raw/gzip package guards without runtime network translation or a new decoder dependency.

The release-72 candidate includes the localization work and the subsequent setup/session fixes. It is built and verified but remains uninstalled following the earlier automatic approval block on USB installation. Release 70 remains the installed version. See the [localization validation](developer/VALIDATION-LOCALIZATION-2026-11-12.md) and [setup walkthrough](developer/VALIDATION-SETUP-WALKTHROUGH-2026-11-12.md).

## Technical terminology

Use the [PixLite and AV glossary](TRANSLATION-GLOSSARY.md) when editing either Beta catalog. It separates SHOWTime scenes/lists from panel cues, Live mode from intensity-source priority, percentage intensity from amperes, and eFuse trips from physical fuse failure. Compact list headings use short forms; their descriptions explain the full terms. Catalog wording is an editorial translation, not an official Advatek language approval.

Connection-state refreshes, AUX capability explanations, current/stale telemetry, group/media counts and host Simulator labels also use the catalogs. The Simulator render signature includes the active language so a view-only language change can refresh its labels without a configuration write.

Auto-lock duration choices, explicit RGBCCT W/X assignments, diagnostics connection summaries, connection-warning banners, controller-list playback modes and color-input validation also translate at display time. Warm/cool wording describes the configured white roles; W/X channel identifiers and stored mapping values remain unchanged.

Generated mandatory blackout warnings translate at display time using explicit model provenance. User-defined messages are preserved, including ones that match a default English warning. Defaults and example cue/page names are saved content and retain their stored wording.

## Editing translations

- `mock/i18n.ts` provides text, escaped HTML literals, application-owned status/error translation, numeric formatting and bundled language loading.
- `mock/locales/en-US.ts` defines source keys and US English fallback text. Source keys may retain older wording or British spelling for compatibility; rendered default copy uses concise US English. Edit display values in all three catalogs together, without changing persisted states or source keys.
- `mock/locales/fr.ts` and `mock/locales/es.ts` contain Beta translations. They need native-speaker terminology and venue review before a release-quality claim.
- Keep source keys and indexed placeholders such as `{0}` stable in every catalog. Reorder complete placeholders when grammar requires it. Never put markup into a translated literal. HTML translation escapes literal chunks and retains already escaped arguments or intentional application markup.
- Translate whole messages rather than concatenating translated words. Use `L.message` only for application-owned errors or states, never for user labels or file names. Protocol enums, selectors, persistent keys and numeric wire values must remain unchanged.
- Add new interface copy to all three catalogs. `tools/check-locales.mts`, run by test and build, checks duplicate keys, key parity, nonempty values, placeholder parity and registered literal calls. Catalog parity alone cannot detect interface strings that bypass localization; exercise menu options, errors and periodic status updates in the browser as well.

English ships with the application. French and Spanish are separate local JavaScript modules loaded only when needed; all catalogs are included in the device gzip package. There are no translation services, remote fonts or runtime internet calls. The existing CSP retains `connect-src 'none'`.

## Evidence boundary

Node checks cover migration, backups, invalid locales, message fallback, literal escaping, placeholders and decimal formatting. Disposable browser tests cover the passcode-gated list, SVG flags, a single ticked choice, both surfaces, all twelve Spanish route headings, French panel fit, draft/name/output preservation, signed-out behavior and reload/session boundaries. This is browser evidence, not native LCD rendering or embedded authentication qualification.

## Native implementation

`panel_i18n.c` translates authored labels and fixed dropdown choices from the shared catalogs plus `native-messages.json`. Copied user content is excluded. Bounded bindings update existing controls when the saved language changes; unknown messages retain English. Native printf placeholders are checked separately. Generated Latin supplements use the same licensed Montserrat font at the existing six sizes. They do not change the QWERTY layout or existing input validation. French and Spanish remain Beta, with diagnostic-message and physical layout review required.

Native controls share keyboard geometry and text roles: left-aligned headings, field labels, editable text and explanatory messages; centred button captions, PIN masks and numeric values. Setup branding and wake artwork keep their deliberate centred layout. This is consistency by control role, not one alignment for every type of content.
