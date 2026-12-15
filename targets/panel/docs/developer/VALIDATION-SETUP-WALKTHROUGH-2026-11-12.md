# Setup walkthrough, 12 November 2026

The later [web-code display validation](VALIDATION-WEB-CODE-2026-11-12.md) records the confirmed physical checks, resumed coordination and the uninstalled release-73 candidate. The release-72 results below remain historical evidence.

The physical panel is running release 70. Release 72 is a signed, verified candidate containing the prior localization work and the setup fixes below. It is not installed. This walkthrough found defects and remaining implementation gaps; it is not a full product qualification pass.

## Installed-panel results

| Check | Result and boundary |
| --- | --- |
| Web access | Missing authentication and the local Admin default were refused. The hardware-specific web code then worked immediately, without a failed-attempt wait. |
| Request validation | Foreign Origin, missing request guard, stale revision and brightness below the supported range were rejected. The saved profile stayed unchanged. |
| First-use view | The empty controller roster shows setup and its address. The preview reveals by default. All twelve sections render at desktop and phone widths without horizontal document overflow. |
| Draft editing | Page/cue, brightness and wake edits remain unsaved until Save. Draft preview issues no output. Discard restores saved values. |
| Explicit save | One exact temporary configuration save updates page/cue labels, brightness, home page, idle timeout and wake title. Server readback and browser reload match it. |
| Backup | Export matches saved settings and excludes credentials. Invalid imports are rejected; a valid import stays in the draft until Save. Discard restores saved values. A complete import-and-save restore is covered by the synthetic customer workflow, not claimed as a live hardware result. |
| Restoration | The original profile is restored semantically, with the expected revision advance from 9 to 11. Brightness is back at the operator's saved 95%. No credentials, saved networking or ADAR policy were changed. |
| Restart persistence | A normal USB/ROM hardware reset, with no flash-write operation, boots the same release from the same slot. Frame readiness, pointer/web startup and authenticated profile readback pass. Revision 11 and all restored settings survive the reset. No startup faults were reported. This is not a physical power-interruption test. |
| Ethernet and ADAR | Saved automatic addressing and the disabled ADAR compatibility policy remain unchanged. Reading settings is tested; real addressing trials and Assistant discovery are not inferred from these reads. |
| Controller operations | No controller endpoints or output actions were requested. The saved roster remains empty. The standing coordinator STOP instruction remains in force; this work did not resume it or create media fixtures. |

The initial browser script reached its final sign-out step on the Display page, where that control does not exist. Its restoration cleanup passed. A separate follow-up used Network, where Sign out is rendered, and then reproduced the real session defect below. The earlier failure log is preserved rather than presented as a product failure.

## Defects reproduced and corrected in source

1. **Misleading access-code instruction.** The installed sign-in page incorrectly said to use the same code as local Admin settings. It now explains that web access and local Admin use separate codes. The offline Simulator retains its distinct shared-code model.
2. **Unsaved edits survived session end.** The installed `endAdmin` path cleared authentication and transport state but left the editor draft and Draft preview active. Re-authentication could reuse those edits. It now restores the saved draft, resets Draft preview/conflict state and clears pending enrolment fields. This covers explicit sign-out, idle expiry and page exit while retaining the browser's chosen language.
3. **The first navigation click could be lost after editing the wake title.** The text field already updated on input, but its blur/change handler rebuilt the sidebar between pointer-down and click. The installed release reproduced this on a phone viewport: clicking Panel pages left Display selected. Text-input changes now use the lightweight draft update; checkbox, colour and select controls retain full rendering.

The installed release also reproduces the two previously corrected localization problems: English overview captions remain in French, and the selected language returns to English after reload/sign-in. Those fixes were already in the uninstalled release-71 candidate and are included in release 72. They are not described as fixed on the physical device yet.

## Regression and artifact evidence

- Strict TypeScript, all 1,264 catalog entries and all 96 Node tests pass. The new regression fixture also passes a separate strict TypeScript check.
- The new installed-session fixture first failed against the preceding assets, then passes eighteen contexts across Chromium, Firefox and WebKit, empty and populated profiles, and sign-out/expiry/page-exit. English, French and Spanish are exercised. It checks page/cue/group names, brightness, wake title, draft state, language retention and zero configuration writes. Mobile navigation is exercised with an actual pointer click.
- The existing synthetic customer setup workflow passes after the fixes, including adoption, verification, settings, cue/output guard behavior, update-state handling and backup restoration. Its controller and signed-file responses are fixtures, not hardware proof.
- Twenty-seven focused host/embedded evaluator runs pass, totaling 453 assertions for administrator access, display, workspace, network and localization behavior, including their reload checks. Disposable previews close normally. The earlier full offline matrix remains historical evidence; these focused checks cover the new delta.
- Final installed assets: 426,956 raw bytes, 123,697 gzip bytes and 126,983 stored bytes including the manifest. Existing package limits are unchanged. Tested assets were retained and restored with hash equality before the firmware build.
- The release-72 SDK build, signature and board/image contract checks pass. All 55 native source files and generated native artwork match release 70. Signed application SHA-256: `2f2c2120562a53e9ad4a1f2b0d41b133b323360265237c6384f6c2728e0c9cf2`.

Private baselines, redacted summaries, raw test logs, the original failures, serial startup output and the retained candidate are referenced through `.local/current-setup-verification-path.txt`. Raw profiles, addresses, identifiers, credentials and captures remain untracked.

## Remaining verification and implementation

The actual workspace still marks custom splash/wake images, broader visibility settings and custom confirmation rules unavailable. Native multilingual rendering, other parity work, final LCD colour measurement and endurance remain open. Factory reset and credential replacement were not performed on the operator's saved setup. Recovery, interrupted updates and an installed release-72 walkthrough remain unqualified.

The operator has now confirmed all four physical checks: setup address/subnet visible, local Admin opens with 000000, Display shows the saved 95% brightness, and Back returns without freezing. These are human-reported observations, not new instrumented readbacks. The operator also explicitly resumed coordinator work for the A4-S/E16-S gates. Live discovery, scene/playlist behavior, restoration and independent releases still require fresh availability and reviewed bounded scopes. No new allocation or hardware pass follows from the resume instruction. No GitHub push occurred.

The previous USB firmware-installation command was rejected before execution by automatic approval review with only "blocked by policy" supplied. This walkthrough did not retry that command or use an alternative update path. The normal hardware reset did not install firmware. Release 70 remains the verified installed image; candidate 72 supersedes the uninstalled candidate 71 for the next reviewed installation.
