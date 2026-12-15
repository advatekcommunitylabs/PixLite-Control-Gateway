# Swipe and cue isolation, 12 November 2026

Two source gaps were identified: browser and native movement classification depended on move/PRESSING samples rather than also reading the release position, and cue pressed styling appeared before tap/swipe arbitration. The browser also used a short time window for ignoring compatibility clicks.

The browser now checks final displacement in logical panel coordinates, latches drag cancellation until a new primary contact, handles cancellation and unexpected capture loss, and rejects pointer clicks even when their click count is zero. Secondary contacts do not clear cancellation. Keyboard activation remains separate. The orange cue pressed shadow is removed; existing selected-cue styling still follows completed cue actions. Native LVGL samples the final pointer position, cancels lost presses, and removes the cue's pressed opacity/border variation while preserving checked selection styling.

## Verification

- The actual native LVGL host suite passed with new release-only swipes in both directions, release-only short/vertical drags, neutral pressed styling, and the existing sampled drags, slow-swipe refusal, wake-only first touch and deliberate taps. It uses fake board/transport callbacks; no physical output was tested.
- The browser evaluator covers release-only movement, short/vertical/diagonal drags, cancellation, capture loss, delayed compatibility clicks, secondary contacts, keyboard activation and a small-jitter deliberate tap. Existing cue navigation, menu, wake and surface-motion cases also pass across Chromium, Firefox and WebKit.
- Real pointer tests passed 36 drags across three browsers at 390 and 1440 pixels. Both navigation directions, short/vertical/slow drags, moving out and back, neutral pressed styling and six immediate deliberate taps are checked. The pointer test is registered as `npm run test:cue-pointer` and included in `test:all`.
- The existing installed setup/discovery/profile/preview/output-policy/update/backup workflow passed. Strict checking, all 1265 catalog messages and 96 Node tests passed. The pointer driver also passed separate strict TypeScript checking.

Initial validation records are retained: a native assertion used a colour helper absent from this pinned LVGL version, then the host capture lacked its artifact directory; both fixture issues were corrected without relaxing the assertions. The initial narrow-screen pointer fixture did not scroll the preview into view, so its coordinates missed the panel. The corrected test requires visible bounds before pointer input. These were fixture failures, not observed native-device failures.

Native source changes are confined to cue gesture handling and cue pressed styling. The other 54 prepared SDK overlay inputs and generated native artwork are unchanged. There were no live controller, output, ADAR or USB operations. Private source, logs, renders and package records are referenced by `.local/current-swipe-tap-review-path.txt`. Existing profiles, media mappings, authentication and explicit playback confirmations are preserved.

The physical panel has not received this change. Automatic approval review previously rejected USB flashing with `blocked by policy`; no retry or alternate installation route was attempted. A4-S/E16-S gates and accepted restoration/cleanup remain pending before GitHub publication.

Candidate 78 built, was signed and passed board/image-contract verification for ESP32-S3 revision 2, profile schema 13 and storage layout 2. Signed image: 1445888 bytes, SHA-256 `18fb3d10796d755de14a0b268445fd926944583c1c26a2d58612a74eb6009a7c`. All 55 native overlay inputs match the prepared SDK. Installed web assets use 429442 raw bytes and 127876 stored bytes including the manifest, within the unchanged limits. Candidate 78 is uninstalled; the last instrumented installed release remains 70. No firmware writes occurred.
