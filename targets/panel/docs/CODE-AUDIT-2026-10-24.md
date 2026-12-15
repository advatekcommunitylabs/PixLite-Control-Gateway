# Code audit, 24 October 2026

Scope: the offline browser mock, host coordination, Vite transformations, asset packaging, tests and current contributor/user guidance. Baseline commit: `ab56dcd`. No physical panel, PixLite, network interface, installed firmware or external repository was modified. This is a bounded review and regression run, not a claim that every possible defect has been eliminated.

## Reproduced defects and fixes

| Priority | Defect | Fix and regression evidence |
| --- | --- | --- |
| P1 | A delayed passcode save completed after factory reset and restored the previous controllers and operator verifier. | Save captures the admin generation, saved-profile identity and asset generation. A newer reset, import, discard, sign-out or profile invalidates it. Save renders its busy state immediately. Delayed-hash browser regression confirms empty reset configuration survives. |
| P1 | Discovered fixture names entered HTML without escaping. Imported cue/group/page IDs could also enter raw attributes and selectors. | Discovery escapes names/model/IP. Schema validation requires bounded safe IDs and valid nested records before traversal. Tests use literal markup in a fixture name and malformed imported IDs. This was UI injection in the offline mock, not proof of script execution or physical device access. |
| P2 | Configuration validation threw on null nested records, accepted unusable controller addresses, duplicate controller IPs, invalid model labels and nonnumeric revisions. | Reject invalid structures before traversal, validate usable IPv4 addresses and unique controller hosts, bound labels, and require a safe revision counter. Restore validates configuration before using its targets in network validation. |
| P2 | A controller could be adopted at the panel's active static address because ordinary Save only checked configuration. | Save checks the current network against candidate targets, including after asynchronous work. Browser regression confirms the conflicting target stays unsaved. |
| P2 | A slow backup read could replace a newer discarded/reset draft. | File readers capture asset/admin generations. Stale completions are ignored. Delayed-reader regression covers Discard. |
| P2 | Removing a controller left its hidden-file entries behind, preventing a valid Save. | Removal clears both visibility and protected-file rules for that controller. A remove/save regression covers both maps. |
| P2 | SPA sign-in stayed disabled after cooldown unless the user could reach Network. | Cooldown expiry rerenders the current view. A five-failure browser test confirms sign-in becomes usable without reload. Sign-out also consumes pending playback confirmation. |
| P2 | Network approval counted timer callbacks, allowing a throttled tab to extend the window. | A monotonic deadline drives the countdown and is checked again at Keep. Tests advance elapsed time and verify that a late Keep rolls back even before a delayed timer callback. Admin expiry still revokes access and rolls back. |
| P2 | Visibility/protection export and validation treated the fixed sample inventory as the set of allowed controller filenames. Newly returned files could lose policy or fail Save. | Validate bounded root filenames independently of fixture inventory and retain them in backups. Actual playback still requires a current catalogue match, inserted microSD, visibility, connection and capability checks. Missing bindings remain invalid. |
| P2 | Broad helper-name compaction could rewrite ordinary UI text. | Alias only explicit model API accesses and export keys. Build-semantic tests preserve prose, stored fields, full API-name boundaries and module paths. |
| P3 | Unavailable session storage could abort preview startup or its visibility toggle. | Guard session preference reads/writes. The browser regression exercises a denied write. Startup denial handling was reviewed in source; no full browser storage-denial environment was qualified. |
| P3 | The legacy Python server served source without Vite flags, producing a broken preview. | Retire that entry point with direct build/preview instructions. |
| P3 | Packaging checked some response headers but accepted incorrect cache or Vary metadata. | Verify encoding, MIME, cache policy and Vary, and reject fixture-creator leakage. Negative manifest checks are restored byte-for-byte after each run. |

## Scene-list workflow

Output controls now links directly to visible-media configuration. Users can hide specific files or use draft-first **Show all scenes** and **Show all playlists** for each controller. Complete catalogue updates add new files and remove confirmed deletions from the list without creating cue tiles or sending playback commands. Disconnects retain cached lists. File visibility does not delete controller files.

The API's filename bound is 63 UTF-8 bytes including the extension, verified against Advatek Lighting's versioned PixLite Mk3 API v1.9, V20260617, sections 7.7 and 7.9.5. Web labels wrap. Panel labels use two lines, and the full selected name is paged in the notice before Play. Two distinct 63-byte names and a 390-pixel viewport are covered. Raw filenames are never truncated into playback identities.

The host PixLites page temporarily provides a shared fixture creator. Its release-removal notes, source markers and package exclusions are documented in [mock-device creation](MOCK-DEVICE-CREATION.md). The actual embedded build contains none of that creator.

## Verification

- `npm test`: 61 passing Node tests, comprising 59 model tests and two build-semantic guards.
- All 28 browser evaluator files pass, totalling 590 checks. This includes 31 actual embedded-build checks, 15 audit regressions, 17 scene-list checks and seven narrow-layout checks at 390 pixels. Reload suites run immediately after their corresponding suite.
- `npm run build` and `npm run check:assets` pass. Eight device assets remain, with no host Simulator, creator or tab coordination.
- Generated manifest negative cases reject missing Vary, incorrect cache policy, wrong encoding/MIME, duplicate paths, incorrect hashes and incorrect totals. Original bytes are restored after testing.
- Asset totals: 196,591 raw bytes, 61,341 gzip bytes and 63,965 embedded bytes including manifest. The original 192 KiB raw and 64 KiB embedded guards remain unchanged. Raw headroom is 17 bytes, so further additions require real byte reductions or an explicit budget review.
- Removed unused inline SVG groups/metadata without changing PrimeIcons path geometry. Existing notices remain included.
- Updated stale source comments and current workflow guidance. Dated historical test results remain labelled as historical rather than presented as current totals.

## Evidence limits

Controller reads are local completed-list fixtures. There is no live polling parser, ADAR transport, HTTP/WebSocket device client or firmware in this repository. Complete/partial/malformed reads, catalogue overflow and hardware resource bounds still require a real adapter and qualification. The simulated profiles do not establish physical device capacities.

Browser passcodes and tab coordination are interaction aids, not production server authentication or a security boundary. This audit does not qualify hostile same-origin scripts, firmware authorization, durable attempt limits, power interruption, physical display legibility, OTA recovery, heap/flash allocation or long-duration device operation. Those remain in the project validation plan.
