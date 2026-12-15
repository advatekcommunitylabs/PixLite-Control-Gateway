# Installed feature audit, 12 November 2026

The later [browser UI usability audit](UI-USABILITY-AUDIT-2026-11-12.md) records navigation, focus, contrast and presentation improvements. It does not close the installed feature or hardware gates below.

The subsequent [release-70 setup walkthrough](VALIDATION-SETUP-WALKTHROUGH-2026-11-12.md) records current hardware checks, three source fixes in candidate 72 and the remaining qualification gaps. Candidate 72 is not installed. The table below retains its stated release-64 baseline.

The operator's Groups screenshot is release 64's installed workspace. Its unsupported message reflects missing firmware support. Removing that message alone would leave edits unsaved and would not implement group actions.

| Area | Implemented in release 64 | Remaining implementation or qualification |
| --- | --- | --- |
| Overview and access | Installed sign-in, saved profile and preview | Complete all remaining settings in saved/draft preview; reconcile the offline Simulator's credential fixture |
| PixLites | Discovery, explicit adoption, saved MAC/IP roster, identity, catalogue and statistics clients | Current two-controller qualification and complete capability-driven behavior |
| Groups | Release 64 has no group backend | Group membership and per-member file/Live/Blank/Colour cues now have source/offline coverage. Native Areas/direct group selection and group intensity remain open. See VALIDATION-GROUP-CUES-2026-11-12.md. |
| Panel pages | Labels, order, visibility, icons, accents and single-controller file/Live/Blank/Colour cues | Group cue mappings now installed and covered offline. Remaining cue protection settings, physical group qualification stay open. |
| Display | Live brightness preview with explicit Save, home page, sleep timeout and wake text | Palette, uploaded artwork, complete native localization and physical motion/display qualification |
| Visibility | Saved cue visibility | Command, output and per-controller file visibility enforced by both editors and dispatch |
| Output controls | Installed single-controller Colour, intensity, media, Live and Blank flows | Compatible group controls and per-member outcomes; current controller gates |
| Protected actions | Captured single-use confirmation and revalidation | Persisted optional command/file/cue policies and editable messages; mandatory group Blank prompt |
| Network | Ethernet, DHCP/AutoIP handoff, static trial/Keep/rollback and ADAR policy | Hostname and full physical reconnect/conflict/Assistant qualification |
| Backup and reset | Redacted installed profile export and import to draft | Full new settings coverage, installed authenticated factory reset and recovery |
| Firmware updates | Signed-image and inactive-slot code, bench-gated upload endpoints | Full uploaded-file, interruption, rollback and recovery qualification on the final configuration schema |
| Diagnostics | Controller inspection and observed-state reads | Remaining panel diagnostics and explicitly confirmed restart workflow |
| Final release | Backlight controls and stored brightness | Physical LCD colour measurement, endurance, A4-S/E16-S gates, restoration and explicit releases |

Implementation must preserve draft-only edits, explicit saves, MAC-bound identities, single-use confirmations, no output on setup/save/preview/reconnect, no uncertain retries and per-member results. Existing custom credentials and settings must survive migration. Wi-Fi and Bluetooth remain disabled.

The current controller coordinator is explicitly stopped. This audit does not resume it or authorize controller traffic. Source and offline work can continue; GitHub push remains conditional on the required controller gates. Rows stay open until their actual implementation and evidence are recorded.

Release 66 now contains the group configuration and saved group cue implementation. USB/application readback, first-frame startup, another normal restart and schema 13 profile persistence pass with the saved configuration preserved. This updates the Groups and Panel pages rows only; all other open work remains open. The controller coordinator is still stopped and no GitHub push occurred.

A read-only check of all twelve installed web sections passed without page errors or mutation requests. Desktop and mobile Groups screenshots show the editor and its empty-roster prerequisite instead of the unsupported message. Display artwork, broader visibility and custom protection remain explicitly unavailable. The subsequent release 67 delta labels unbound cue templates explicitly and uses real saved group captions. Browser contexts closed after the check.

Release 67 is installed with the caption and native view-cleanup corrections. Application readback, normal restart, unchanged profile bytes and all twelve installed route checks pass. Remaining rows still require implementation or qualification; this is not complete parity.
