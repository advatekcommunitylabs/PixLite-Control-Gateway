# Group cue implementation, 12 November 2026

The installed workspace now has durable Groups and group cue targets. Each file cue retains one raw scene or playlist filename per member. Group editing preserves retained members, drops explicitly removed members and leaves new members unmapped. Missing selections remain editable and are hidden from operator cue pages. Removing a referenced group is refused. Save, reload, discard and redacted backup retain these mappings without issuing output actions.

Native cue confirmation captures the roster, addresses, action, per-member filenames, repeat and Colour values. It pages through every member before enabling Confirm. Blank uses the same mandatory confirmation. Dispatch is sequential, bounded by the original single-use confirmation and dispatch deadlines, and makes at most one action call per captured member. An uncertain result is retained without retry. Members not reached before expiry remain blocked. This does not provide synchronised playback or atomic group writes.

Colour captures semantic channel values and explicit per-controller white roles. Every current member pixel layout is checked before the first group Colour write. Each controller's existing action client repeats its own identity, layout and readback guards. Unknown or incompatible layouts block the group. This cannot guarantee simultaneous unchanged layouts across independent devices.

The native Last action view pages individual results. The authenticated last-action endpoint preserves member MAC, address, raw filename and outcome, including unknown and unattempted members. Its browser preview pages bounded text. Native label/style/reorder and removal move group mappings with the cue. Complete catalogue reconciliation keeps separate missing-member bits, so one recovered member cannot clear another member's missing-file state.

## Persistence and recovery

Schema 13 appends the bounded group cue arrays after the frozen schema 12 boundary. Older records migrate in memory without a startup write. The maximum record is 62,432 bytes. Profiles and temporary receive buffers use bounded PSRAM allocation, with no internal-RAM fallback. The UI heap remains 96 KiB.

New profile features cannot be written while the actual VALID recovery slot lacks the required schema. Ordinary settings can still use schema 11 encoding while new groups and cue arrays are empty. Group configuration requires schema 12 support in both slots; group cues require schema 13. An incompatible or unreadable recovery descriptor refuses the write before persistence. HTTP reports an explicit recovery precondition error.

The largest authored wire fixture, 48 cues with 16 maximum-length file mappings each, measures 97,640 bytes. Profile receive and backup bounds are 128 KiB. The request has one original ten-second body/parse admission deadline. Export uses compact JSON for schema 13 to keep the supported maximum within the import bound.

## Offline evidence

- Strict TypeScript, 914 locale-message checks and 93 Node tests passed.
- Full protocol host fixtures passed, including schema 11/12 migration, compact encoding, per-member files, incomplete mappings, strict wire validation, request expiry and recovery preconditions.
- The pinned SDK NVS generator and reader round-tripped maximum schema 7 through 13 records plus another maximum schema 13 replacement in the existing 262,144-byte profile partition. The previous seven flash partitions remain unchanged. This is packing evidence, not real-device endurance or interruption qualification.
- Full native host fixtures passed at the existing 96 KiB UI heap limit. Group coverage includes 16 distinct files, reviewed confirmation, cancellation, partial/unknown outcomes, expiry without retry, per-member deletion and all-layout Colour preflight. Existing cue, wake, swipe, Colour, intensity, networking and lock regressions passed.
- Chromium, Firefox and WebKit passed installed Groups and group-cue journeys at desktop 1440 and mobile 390 widths. These use intercepted endpoints and issue no controller output requests.
- The final unsigned firmware candidate compiles in the pinned SDK. It occupies 0x160000 bytes before its signature sector in a 0x500000-byte app slot.
- The installed web package measures 429,417 raw bytes and 129,907 stored bytes including its manifest. The installed raw growth guard changes from 416 to 420 KiB; the 128 KiB stored guard is unchanged. Guide structure checks passed.

The first added native paging button exhausted the existing Colour fixture heap. It was changed to lazy allocation and cleanup; the original heap limit was retained and the full native suite then passed. Early profile fixture stack exhaustion was fixed by moving large test-only copies to static storage, not by increasing production stacks. A group capacity fixture initially changed membership without updating its new mappings; separate fixture ownership corrected that invalid test setup. The raw web growth guard initially rejected the larger editor; its measured 4 KiB adjustment is recorded above.

## Remaining boundaries

This closes group cue source and offline behavior. Direct native Areas/group browsing and group intensity controls remain separate work, as do the other open rows in PARITY-AUDIT-2026-11-12.md. Controller behavior still requires the A4-S and E16-S gates. Their coordinator remains stopped by the user's instruction. No controller traffic, fixtures or GitHub push is authorized by these offline results.

## Physical installation and persistence

Release 66 is installed, with release 65 retained in the other app slot. Both are signed, schema-13-capable builds of the same group-cue source. USB readback matched both applications. The bootloader, partition table and panel identity matched the retained images. Application installation preserved NVS, the dedicated profile partition and the storage partition. Each new image accepted its trial boot, drew its first frame, registered pointer input and started HTTP. A subsequent ordinary restart passed for each image, with both OTA states VALID. No startup fault was detected in the bounded serial captures.

The active release 66 signed application SHA-256 is `4546238e5c411edc67afc56cfc0e284e25709c122bd67871a724a09f2c5fafe5`. The release 65 fallback SHA-256 is `fb0448585dd8ad0f6b7b0dabf5e6b0edc3e6be4cce3a05490d90bd13169ce1f7`.

Two explicit same-values profile saves exercised the recovery boundary without changing configuration values. Release 65 stored schema 11 at revision 8 while release 64 remained its fallback. After release 66 booted with release 65 available, the same settings stored as schema 13 at revision 9. Raw USB profile readback and the pinned SDK NVS reader confirm both encodings. The final restart and authenticated HTTP readback retained the original settings, including 95% brightness and an empty controller roster. The served entry page and application bundle match the packaged assets. These checks do not claim a real multi-controller group save or output test.

The final linker map has 32,320 static DRAM BSS bytes, versus release 64's 79,280. This is a static link measurement, not measured runtime headroom or performance.

Private installation manifests, raw NVS/identity images, serial logs and saved profile bytes remain outside tracked source. The current review pointer is `.local/current-full-parity-review-path.txt`. USB handles and boot-log serial ports were closed after each procedure. There were no controller requests, media fixtures, GitHub pushes or coordinator changes.

A final read-only Chromium review opened all twelve installed workspace sections with no page errors, output calls or configuration writes. Groups desktop/mobile layout was visually inspected. The initial audit selectors failed against compacted IDs and an ambiguous duplicate action; the corrected audit uses the named Configuration navigation. Those were audit-fixture failures, not production fixes. This route review is not interaction coverage for every feature.

## Release 67 review delta

The installed route review found that unassigned legacy cue templates still displayed prototype target captions. The editor now labels them Unassigned playback, and group cue rows use the actual saved group name and kind. The browser regression explicitly includes both a mapped group cue and an unassigned legacy cue. All six engine/viewport contexts pass.

The lazy native member-results pager is now released on every path that hides its surface, including screensaver and navigation. The full native suite passes, with an added group-results-to-sleep assertion. The 96 KiB UI heap remains unchanged. These changes do not replace the remaining native Areas/group controls or the other open settings.

An initial edit introduced a non-UTF-8 separator byte, which the production builder refused. The files were repaired as UTF-8 and strict checks, the production build and packaging passed before staging. The final web package is 429,559 raw bytes and 129,917 stored bytes including its manifest, within the retained 420 KiB raw and 128 KiB stored guards. Release 67 keeps schema 13 and needs no new configuration save.

Release 67 is now installed and VALID in slot 0, with release 66 VALID in slot 1. Its signed application SHA-256 is `d5f102c62f0de9ab36f26b8d2dc8762ce99ea1464c5c03efa111914e6bc72cbf`. USB application and retained-image readback, trial acceptance, first frame, pointer registration, HTTP startup and a subsequent ordinary restart pass. The profile partition bytes exactly match release 66 after its schema 13 save, retaining revision 9 and the original settings. No extra configuration save was made for release 67. Authenticated profile and served-bundle readback pass. A second read-only review of all twelve installed web sections confirms the corrected unassigned captions, with zero page errors or mutation requests. Browser contexts and USB ports closed after the checks. No controller traffic or GitHub push occurred.
