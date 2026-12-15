# Group configuration foundation, 12 November 2026

This increment implements saved group configuration. Group cue execution, grouped output controls and native group result screens are still open. It has not been built for or installed on the physical panel. Release 64 remains installed.

Schema 12 appends up to eight groups to the existing profile. Each has a unique bounded ID, a name of up to 24 printable ASCII characters and nonempty membership among the sixteen saved controllers. Internally, membership is a bitmap within that same atomic roster/profile record. HTTP and backup membership uses full MACs, with canonical ordering from the roster. Reordering the roster therefore cannot silently retarget a group. Duplicate or unknown members, duplicate IDs, hidden unused group data, empty groups and excess counts are refused.

The installed Groups editor now has draft-only creation, naming, membership and removal. Explicit Save uses the existing authenticated revision-bound profile route. Reload, discard and import restore group state; sign-out discards the draft. Removing an adopted controller while a group references it is refused. Old firmware remains visibly update-required rather than pretending to save unsupported data. No setup, edit, save, preview or reload sends a controller request.

The existing profile parser now initializes its complete output before each document. A valid repeated parse previously appended playback counters into the prior result. The repeated-document regression now passes, with no relaxed schema, filename or JSON bounds.

## Evidence

- All 91 Node tests, strict TypeScript checks and locale checks pass.
- Chromium, Firefox and WebKit each pass the installed group journey at 1440 and 390 pixels: draft isolation, explicit Save, reload, discard, empty-member refusal and the eight-group cap. All API traffic is intercepted.
- The full C protocol suite passes current storage, schema 11 read-only migration, malformed/unknown records, membership validation and the existing authentication, ACD, output and OTA guards.
- The maximum escaped 48-Colour-cue profile with eight full groups is 29,384 JSON bytes, below the unchanged 32,768-byte HTTP body bound.
- The SDK generator and reader round-trip the actual C-produced maximum records for schemas 7 through 12, plus current-record replacement space, in the unchanged 262,144-byte configuration partition. The schema 12 maximum is 13,184 bytes. All prior partition entries match. This is host packing evidence, not physical NVS persistence qualification.
- The full native host suite passes with the unchanged 96 KiB LVGL pool. Existing mode and Colour retention batches retain equal minima.
- The installed asset package is 127,955 bytes including its manifest, below the unchanged 128 KiB storage guard.

Private logs and generated records: `.local/full-parity-20261112-015009/`. Failed intermediate checks are preserved, including assertions updated for the new current schema while retaining explicit old-schema tests.

## Deployment and remaining work

Existing schema 11 records migrate in memory without rewriting saved bytes. A schema 12 Save requires schema-aware firmware: release 64 cannot interpret the new record. Deployment must establish a compatible recovery image before enabling writes, and qualify saved-state preservation and reboot on the actual panel. Do not treat host migration as that qualification.

Group action capture, per-member file mapping, identity/capability revalidation, cancellation, bounded dispatch and per-member results remain required. The [full audit](PARITY-AUDIT-2026-11-12.md) records the other visible implementation gaps. The controller coordinator remains stopped. A4-S/E16-S gates and GitHub push remain pending.
