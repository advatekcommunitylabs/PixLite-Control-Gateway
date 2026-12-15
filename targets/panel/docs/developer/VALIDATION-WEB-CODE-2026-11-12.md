# Web access-code display, 12 November 2026

The requested longer reveal is implemented as two minutes in the native touchscreen source and the offline Simulator. It affects only deliberate display of the factory web code. The code still clears on closing the view, lock, sleep or replacement of the factory code. Custom credentials are never shown. Administrator sessions, failed-attempt policy, touchscreen unlock and reset/command confirmation deadlines are unchanged.

## Checks

- The existing native LVGL host suite passed, including the setup and More reveal paths, the 120,000 ms timer, closing, replacement of the default code and expiry. The host renderer is not physical LCD proof.
- Strict TypeScript, all 1,265 catalog messages and all 96 Node tests passed.
- Twelve focused browser evaluator/reload runs passed across Chromium, Firefox and WebKit, totaling 204 assertions. The maintenance fixture verifies that the code remains visible beyond the former 30-second cutoff and hides after two minutes. Existing administrator and More-menu checks passed.
- Production, ordinary embedded and installed web builds passed. The installed package is 429,239 raw bytes, 124,352 gzip bytes and 127,638 stored bytes including the manifest, within the unchanged guards.
- The ESP-IDF release-73 build passed. All 55 application-overlay inputs matched the prepared SDK, with only `main.c` changed from the preceding native source. Generated native artwork is unchanged.
- The 1,445,888-byte signed candidate passed signature and board/image-contract verification for the last verified installed release 70, profile schema 13 and storage layout 2.

Signed application SHA-256: `0208886e819653e1987818a33ba6d6ac1149f22c36931dcfbf6b5a0a04e2594e`.

Candidate 73 includes the preceding browser usability work and supersedes uninstalled candidate 72 for the next reviewed installation. It has not been installed, and no firmware writes occurred. The earlier USB installation command was rejected by automatic approval review with only "blocked by policy" supplied. This work did not retry that command or select another installation route.

Private source pins, the retained prior SDK build inputs, native renders, browser records, package and signed candidate are referenced by `.local/current-web-code-review-path.txt`. Signing keys and private artifacts remain untracked. Owned test previews and local check/build/sign processes were closed.

## Human confirmation and controller coordination

The operator confirmed that the setup address and subnet are visible, local Admin opens with 000000, Display shows 95% brightness and Back returns without freezing. These observations apply to the existing panel image and are human-reported, not new instrumented results or a test of the longer reveal.

The operator explicitly resumed A4-S/E16-S coordination. The Node Red coordinator acknowledged the resume and is reviewing a fresh discovery-only scope. No controller grant, media fixture or playback pass has been inferred. Current availability, identity, baseline, producer/consumer contracts, restoration, independent shutdown and explicit releases remain required. GitHub publication remains gated.
