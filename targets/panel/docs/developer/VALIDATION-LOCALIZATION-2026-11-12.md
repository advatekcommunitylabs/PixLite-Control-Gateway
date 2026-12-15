# Installed workspace localization, 12 November 2026

The installed web workspace and browser touchscreen preview now route application-owned copy through the shared English (US), French and Spanish catalogs. This closes the mixed-language overview shown in the report and extends the same treatment to controller and group editors, cue bindings, output controls, networking and ADAR, backup, firmware status, diagnostics, confirmation dialogs, accessibility labels and application-owned errors.

Sidebar labels wrap left-aligned beside icons that retain their width. Percentages use locale formatting. The preview refresh button retains its 92 by 44 touch area with smaller text and no horizontal padding so translated labels fit. The media screen uses the same compact treatment within its existing 162 by 44 Output controls button. User/controller names, addresses, filenames, protocol enums and stored numeric values remain unchanged. Group/member results translate their application-owned states separately from user content.

Installed language selection is an origin-specific browser preference retained through sign-in and reload. It does not save a device profile, increment its revision or change credentials. The offline Simulator retains its existing shared-language behavior. The native LCD still renders English; multilingual fonts, native layouts and a persisted device-language setting remain separate work. French and Spanish retain Beta labels pending native-speaker AV review.

## Catalog and build checks

All 1,264 message keys have matching, nonempty values and placeholders across the three catalogs. The checker additionally rejects unregistered literal conditional messages, panel-web errors and raw interface HTML. Node coverage checks every catalog value through build-local IDs, escaping, placeholders, number formatting, pruning and cache identity. Canonical errors stay English internally, independent of the selected view language, then translate at display time.

Embedded catalogs are pruned after tree shaking, retaining dynamic patterns, static HTML and application-owned HTTP errors. Catalog and retention-input changes affect immutable asset cache identity. No translation service, runtime decoder dependency or network asset was added. Existing 420 KiB installed raw and 128 KiB stored limits are unchanged.

## Browser checks

The synthetic installed localization matrix covers three engines, two widths (1440 and 390), empty and configured profiles, three languages and all twelve routes: 432 route cases. Additional focused control cases cover the preview Output controls status, nested intensity navigation and button fit. It also checks read-dialog labels, explicit synthetic RGBCCT layout reads, translated channel accessibility names, preview button clipping, locale retention through reload, sidebar geometry and preservation of saved/user content. Requests are intercepted at a synthetic origin; external requests and unapproved writes fail. These are browser fixtures, not real controller tests.

Two existing fixtures needed synchronization corrections. Group-cue saves now wait for the completed editor state after the response. The injected wrong-action Colour test mutates and invokes the same element in one evaluation, preventing a periodic render from replacing the element between mutation and click. Original failure logs and source snapshots remain private. Production guards, case assertions and timeouts were retained.

## Validation and installation state

Strict TypeScript and all 96 Node tests pass. All 432 main localization route cases and 36 focused control cases pass. The full offline suite passes across Chromium, Firefox and WebKit, including 4,752 responsive layouts, 366 responsive interaction checks, 396 documentation layouts and 24 documentation flows. Its disposable preview servers close and their listening ports are absent. The final media-button font adjustment was checked separately by the focused three-engine matrix; those runtime assets are byte-identical to the final installed package.

The final installed package has 427,002 raw bytes, 123,679 gzip bytes and 126,965 stored bytes including its manifest. All guards remain unchanged. SDK compilation and signed-image contract verification pass for release 71. All 55 native source files match release 70, and the regenerated native artwork is byte-identical. Signed application SHA-256: `80580c0d06cf13c8cf28d131fcc6b50b244fae7b293ec7159b2d2694008822e4`.

Release 71 is **not installed**. Automatic approval review rejected the USB installation command before its process started, reporting only "blocked by policy". No flash, OTA-selection write, reboot or release-71 actual-device browser verification occurred. Release 70 remains the last installed and verified version. Do not treat the source, synthetic browser checks or signed candidate as installed translation qualification. The saved profile was read before staging as schema 13, revision 9, brightness 95%, with no saved controllers; no configuration write was made for localization.

The candidate, package pins, test logs, earlier fixture failures and signed stage pointer are retained privately through `.local/current-localization-path.txt`.
 The A4-S/E16-S output gates remain open, the controller coordinator remains stopped, and no GitHub push is authorized by these localization checks.
