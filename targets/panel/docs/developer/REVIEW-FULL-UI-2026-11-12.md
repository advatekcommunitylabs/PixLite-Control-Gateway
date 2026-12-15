# Full UI review, 12 November 2026

Publication is on hold. The operator requires both the A4-S and E16-S gates before the next GitHub push and explicitly chose to keep the Node Red coordinator stopped. There is no current controller allocation, producer session or fixture set. No controller traffic, fixture creation or cleanup was performed during this review.

The review starts from `c341b3674ee2cf54a131e642945d4c5c5e2468ed` on `codex/panel-firmware-parity`. Release 59 is now installed by USB and passes application readback, accepted startup, a second restart and served-workspace verification. Release 58 remains the valid fallback. The operator confirmed readable controls, live unsaved brightness and Back restoring 85%. Nothing has been pushed to GitHub.

Current installation: the subsequent release 60 moves Save to the far right and retains release 59 as its fallback. The release 59 evidence below remains historical; the release 60 follow-up is recorded separately.

## Findings and corrections

| Finding | Correction | Boundary |
| --- | --- | --- |
| Standard native fields and keyboards inherited LVGL's light palette; the intensity slider inherited blue. | Initialize the shared native theme with the existing panel accent, muted colour, dark controls and Montserrat 16. The brightness handle retains its explicit silver style. | Native host rendering and constrained-heap regression. Physical rendering still requires verification on the new image. |
| Installed Groups, Visibility and Protected actions exposed editable mock settings that the device profile cannot persist. | Replace these editors with capability guidance. Cue visibility remains editable in Panel pages; controller actions continue to require confirmation. | This corrects misleading controls. Group playback and custom visibility/confirmation policies remain unimplemented parity requirements. |
| Installed Display offered custom palettes and splash/wake images that its profile cannot save. | Remove the unsupported editors from the installed build. Keep supported cue accent/icon, brightness, home, idle, wake title and lock settings. Explain the artwork limitation. | The browser mock retains its existing editors. Custom installed artwork and palettes remain unfinished. |

The profile's strict save comparison is retained. Injecting unsupported settings must still fail before a write. No protocol, controller transport, credential, persistence schema or output confirmation rule is weakened.

## Review coverage

Native captures cover setup, administrator sign-in, cue pages, More, browser access, Display, sleep settings and screensaver, operator lock, controller list, scene/playlist browsing, repeat, playback confirmation, colour and intensity controls, power/fuses, diagnostics, cue label/style/action/colour editing, IPv4 fields/keypad/trial and ADAR settings/name editing. Captures are host renders, not LCD photographs or colour calibration.

The installed visual sweep covers all 12 web sections at 1440 and 390 pixels, normal and reduced motion, in Chromium, Firefox and WebKit. It also captures saved previews and dark-theme output controls. The final capability notices and Display view receive a further 144 captures across English, French and Spanish with no horizontal-overflow or unsupported-editor assertion failures. Synthetic APIs intercept all requests. This does not prove discovery or playback against actual controllers.

Private evidence is kept under `.local/full-ui-review-20261112-001046/`. Initial harness failures, corrected runs and pre-review generated outputs are preserved separately. The initial installed fixture launch used an incomplete private output layout and one stale asset path; these failures are not claimed as device defects. The added installed regression initially used an editor ID renamed by the asset compactor; it now selects the public section state.

The complete starting-source offline suite returned exit 0: 88 pure tests, 3,081 evaluator checks, 4,752 responsive layout combinations with zero failures, and 396 guide layouts plus 24 guide flows. Its disposable previews closed normally. These counts describe the starting mock bundle, not physical controller operation.

After the corrections, strict checking and all 911 locale entries pass. All eight installed fixture families pass, using the corrected discovery regression and seven focused fixture runs. These cover shared saves, observations, network trials/rollback, cue appearance, Live/Blank and Colour cue drafts, intensity and colour actions with fake transport. The final native suite passes with 27 captures and retained-heap checks. The theme leaves 10,032 bytes free in the demanding Colour editor fixture, within the unchanged 96 KiB pool.

Release 59 builds with the pinned ESP-IDF 5.5.1 environment and passes signed-image, current profile/storage descriptor, protocol and OTA host checks. Its installed web package uses 126,959 stored bytes against the 131,072-byte guard. The signed image SHA-256 is `681c1b7fc35474ea0263aebbdd7100d83678cba687dc9853163de8ec18e93db5`. The build still reports the pre-existing unused `ESP_HTTPS_SERVER_ENABLE` defaults warning; it is not described as warning-free.

## Release 59 USB and panel-only readback

The matching ESP32-S3 revision 0.2 on COM3 was checked before writing. Release 59 occupies slot 0 at `0x20000`, OTA sequence 11, accepted/VALID. Release 58 in slot 1 at `0x520000`, sequence 10, remains VALID and matches its retained image. Bootloader, partition table and provisioned identity match their prior images. The application write preserves the sampled NVS and panel configuration bytes; the storage filesystem checksum is unchanged. OTA selection changes intentionally. No eFuse or security setting is changed.

Install and verification returned exit 0 in 76.531 and 52.687 seconds respectively. Both boots report the expected app offset, frame ready, registered pointer input and HTTP service without a startup fault. The verification invocation performs no flash write and closes its serial handle.

The panel-only Ethernet check at the current reported address verifies the expected Ethernet MAC and exact new index HTML. Five incorrect administrator codes return 401, and `000000` succeeds immediately afterward in 0.109 seconds. The authenticated profile is byte-equal to the pre-update response: schema 11, revision 6, brightness 85, zero saved controllers. Network status reports the link up. These checks perform no configuration write or controller request. They do not qualify A4-S or E16-S operation.

The operator answered "All three checks pass" after checking readable dark controls, live unsaved brightness and Back restoring 85%. This is a limited physical functional assessment. It does not establish measured LCD colour accuracy, calibrated luminance, latency or complete native/mock parity.

A follow-up read reports revision 7 and brightness 95%. The operator explicitly confirmed pressing Save for 95%. Only revision and brightness differ from the pre-review profile. This intentional setting is retained; it is not an unexplained preview write or an automatic restoration to 85%.

## Release 60 follow-up: Save at the far right

The operator requested Save at the opposite end of the Display action row. The order is now **Back, Sleep screen, Network settings, Save display settings**. This changes three native layout positions only. The native host suite passes, including an actual pointer click on the new leftmost Back button that cancels unsaved brightness without saving. The rendered row was visually inspected. The installed web assets are unchanged, so its earlier browser checks are retained.

Release 60 builds and passes signed-image preflight for the current profile/storage contracts. Its signed SHA-256 is `b6ba55099fca13e6b6f76540146eafedae38f83f120b6171a9a0a16a1ca0e27c`. USB install and verification return exit 0 in 76.469 and 52.954 seconds. Slot 1 at `0x520000`, sequence 12, is accepted/VALID. Release 59 at `0x20000`, sequence 11, remains VALID and matches readback. Bootloader, partition table, identity, sampled settings bytes and storage checksum are preserved under the same checks.

Both boots report frame ready, pointer registration and HTTP startup without a startup fault. After the second restart, the served workspace matches the current assets and the profile is byte-equal to the pre-install response: revision 7, brightness 95%, zero controllers. No configuration write or controller request is sent by this verification. Evidence is kept privately under `.local/save-right60-20261112-003615/` and its external firmware stage.

## Required controller gate

The old 27 October File helper and its 102-input binding are historical evidence only. They neither bind this firmware nor authorize a new run. Earlier completed read-only/no-media scopes are not replayed.

Before either physical positive gate, obtain fresh reviewed current-source bindings, target identities, role/capabilities, verified HTTPS, both-target healthy Color/Live baselines and a finite coordinator allocation. Root alone owns `NR-Audit-A.scn`, `NR-Audit-B.scn` and `NR-Audit.pl`; all six dependency byte/hash proofs and current semantic attestation must precede the consumer grant. Test the actual current implementation, not only the historical synthetic or Node helper.

Apply the agreed per-target request/write caps, explicit scene and playlist parameters, ACK plus self/other-state checks and exact restoration of every preserved output/configuration field. An uncertain result retains the hold and permits no automatic retry or corrective write. Independent process/transport/Job shutdown, explicit consumer release, separate Root cleanup and final release remain mandatory.

The A4-S and E16-S gates are **not run**. GitHub push and merge are **not performed**. Full mock parity, live ADAR/Assistant behavior, final measured LCD colour/brightness calibration and other documented release gates must not be inferred from this UI review.
