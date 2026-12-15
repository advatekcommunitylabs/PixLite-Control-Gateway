# Empty commissioning, 12 November 2026

Fresh commissioning starts with one empty cue page. Saving the first controller leaves that page empty. The installed editor starts from empty factory state before sign-in and no longer offers the built-in example-cue picker or its insertion handler. A user explicitly adds a playback cue, chooses its target and media, and saves it. Existing saved cues are preserved, including profiles migrated from older images. Explicit Simulator demo actions remain separate.

## Validation

- Strict application/tool/type checks, 1265 translated messages and all 96 Node tests passed.
- A dedicated fixture passed in Chromium, Firefox and WebKit. Each engine checked fresh commissioning at 390 pixels and an existing profile at 1440 pixels. It verified an empty pre-sign-in state, zero cues after the first controller save and reload, one cue only after explicit Add and media selection, no automatic media selection, and preservation of eight existing cues through save/reload. No output or discovery endpoint was called.
- The existing installed setup/discovery/profile/preview/output-policy/update/backup workflow passed. The new fixture passed separate strict TypeScript checking.
- The actual native profile-store host suite passed. Its existing assertions cover zero factory controllers/cues, authoritative empty profiles, reload and legacy migration. Native source was unchanged. This is held-host evidence, not physical commissioning.
- Production, ordinary embedded and installed web builds passed. Installed assets use 429094 raw bytes and 127732 stored bytes including the manifest, within unchanged limits.

The initial browser fixture encountered a Firefox sign-in timing failure. The corrected fixture waits for an enabled sign-in field and uses the same controlled clock approach as the existing installed workflow. No production authentication rule was changed. Initial native host compilation lacked the runner's empty esp_partition header; adding that fixture header allowed the unchanged profile-store suite to compile and pass. Both initial logs are retained privately.

Private checks and package records are referenced by `.local/current-empty-commissioning-review-path.txt`. The current panel was not reset or modified. Candidate installation remains blocked by the earlier automatic approval review rejection of USB flashing (`blocked by policy`). A4-S/E16-S gates, restoration, independent stop and cleanup remain required before GitHub publication.

Candidate 76 built, was signed and passed image-contract verification for ESP32-S3 revision 2, profile schema 13 and storage layout 2. All 55 native overlay inputs match the prepared SDK and native artwork is unchanged. Signed image: 1445888 bytes, SHA-256 `17a26bbd9ae2b86093f0c5f1e91b5a6727168a027605e4b48268e0e110798cd1`. It is not installed. The last instrumented installed release remains 70. No firmware writes occurred, and no alternate installation route was attempted.
