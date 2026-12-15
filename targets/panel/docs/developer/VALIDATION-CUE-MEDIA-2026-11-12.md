# Automatic cue media, 12 November 2026

Panel pages loads a missing saved-controller catalogue when a file cue is opened or its target changes. Individual and group selectors now share the same controller-bound cache. Loading and read errors are displayed inline, with an Operator password field and explicit Refresh. Cached catalogues and repair mappings survive failed or incomplete reads. Confirmed empty catalogues remove available choices without deleting the stored mapping. Reads never select a file, save a profile or send playback.

The existing verification routine is shared rather than duplicated. One read is in flight at a time. Cache entries bind MAC, saved IP and profile revision, and administrator epoch/session checks reject stale responses. A failed automatic read is not retried automatically. Save controls remain disabled during a read.

## Validation

- Strict application, host-tool and type-test checking, 1,265 catalog messages and 96 Node tests passed. New UI wording reuses checked translations.
- The dedicated installed-cue fixture passed six contexts: Chromium, Firefox and WebKit at 390 and 1440 pixels. Each context issued nine controlled reads, with maximum concurrency one and zero output, profile-write or discovery calls. It covers delayed A-to-B target changes, cache reuse, hidden files, missing-card and failed reads, group members, password failure and explicit retry, complete-empty repair mappings, unsaved labels, logout and stale response rejection, and viewport overflow.
- The existing installed discovery/setup/profile/preview/output-policy/update/backup workflow passed with automatic empty-password reads represented as explicit refused fixture reads. Its existing explicit-operation assertions remain intact. Both installed fixture sources passed strict TypeScript checking.
- Browser control confirmed automatic population in the actual installed bundle and no document overflow at 390 pixels. Its console reported no errors. The local fixture servers closed normally and the browser returned to its original blank tab.
- Production, ordinary embedded and installed web builds passed. Installed assets use 429739 raw bytes and 127868 stored bytes including the manifest, within unchanged 430080/131072-byte limits.
- ESP-IDF candidate 75 built and passed signature and image-contract verification for ESP32-S3 revision 2, profile schema 13 and storage layout 2. All 55 native overlay inputs match the prepared SDK; native artwork is unchanged. The signed application is 1445888 bytes, SHA-256 `7d99ce227e19aaf176ff7ecfc67243f7d17c2e1ba35ecbe8d0a07f42ff08e3ab`.

Run the installed fixture after building and packaging panel mode:

```powershell
npx vite build --mode panel
node --experimental-strip-types tools/package-web-assets.mts --panel
node --experimental-strip-types tests/check-installed-cue-media.mts
```

Private evidence is referenced by `.local/current-cue-media-review-path.txt`. Initial locale encoding and fixture-boundary assertion failures are retained alongside corrected passing runs. Those fixture assertions incorrectly assumed logout removes or hides the editor DOM; the final check tests authorization, discarded results and fresh-session cache invalidation instead. No production authorization guard was relaxed.

Candidate 75 is not installed and supersedes uninstalled candidates 72, 73 and 74. The last instrumented installed release remains 70. Automatic approval review previously rejected USB installation with `blocked by policy`; no retry or alternate route was used. No live controller traffic or firmware writes occurred. A4-S/E16-S playback, restoration, independent stop and cleanup gates remain pending, so no GitHub push or merge occurred.
