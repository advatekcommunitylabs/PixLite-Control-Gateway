# Merge audit

25 October 2026. Reviewed the complete branch against main, starting from
`ad31d4a`. Scope includes the offline SPA and touchscreen renderer, configuration
model, access and confirmation flows, Simulator coordination, translations,
build transformations, asset packaging, guide generator/server, dependencies
and regression tests. This is a code and browser review of the prototype, not
firmware, hardware, penetration-test or certification evidence.

## Findings and changes

| Priority | Finding | Change and evidence |
| --- | --- | --- |
| P2 | A slow operator-passcode Save could commit after the administrator deadline if its periodic expiry callback was delayed. Async imports also relied on generation checks rather than checking the current deadline at completion. | Save, backup import, palette import, artwork processing and firmware-file selection recheck administrator access before committing their result. The regression advances time at hash/read/decode completion, before the periodic timer can intervene. The Save assertion failed before the fix. |
| P2 | Revoking access during firmware-file reading could leave the preview in its loading state after the late result was ignored. | Ending the admin session invalidates pending selection and clears its loading state. A test confirms no file is installed and selection is usable after signing in again. An already running update is not restarted or replayed. |
| P3 | Contributor instructions and the mock checkpoint still described creation from PixLites; a CSS comment referred to an old layout. The retired Python launcher only exited with an error. | Correct current instructions and the layout comment, remove the unused launcher, and keep Vite as the preview path. Preserve applicable migration comments, attribution and license notices. |
| P3 | Complete browser validation depended on local scratch runners. An older availability assertion expected superseded wording. | Add `npm run test:browser`, including primary evaluators and reload companions. Update the wording assertion. Run the connection animation suite with normal motion before its own reduced-motion test. |
| P3 | Catalog value and placeholder validation did not apply to English. | Apply the same checks to all three catalogs. All 866 messages pass in each language. |

No additional merge-blocking defect was found in the reviewed prototype.
The review does not establish that every possible defect has been eliminated.

## Dependencies

All four direct dependencies are build/development tools with active imports:

| Dependency | Pinned version | Use |
| --- | --- | --- |
| `@babel/parser` | 7.29.11 | Parse source and catalogs for localization checks |
| `@gfx/zopfli` | 1.0.15 | Build-time gzip compression |
| `marked` | 18.1.1 | Generate the static guide |
| `vite` | 8.3.5 | Host and embedded production builds |

Babel parser moves from 7.29.0 to 7.29.11 and Marked from 18.0.7 to 18.1.1,
with exact lockfile pins. The unused-dependency review found none to remove;
there are no declared runtime dependencies. `npm prune --ignore-scripts`
found no extraneous installed package. npm audit reports zero known
vulnerabilities at this checkpoint. Optional platform packages in the lockfile
remain necessary for reproducible builds on supported host platforms.

## Validation

- 65 Node tests and syntax checks for every tracked JavaScript source.
- A clean `npm ci --ignore-scripts` install, followed by Node checks and both
  production builds. The local Vite previews were restarted to release a
  Windows native-module file lock before the clean install.
- 102 browser evaluator runs, including seven reload companions per engine,
  with 2,406 passing assertions across Chromium 151.0.7922.34, Firefox 153.0
  and WebKit 26.5. This includes the actual compacted embedded build.
- 4,752 SPA layout combinations, 99 Simulator layouts and 366 interactions
  across both builds, twelve routes, three languages, eleven viewport sizes
  and both panel-preview states.
- Guide checks cover 360 page/theme/viewport combinations and 24 interaction
  flows across the same three engines. Functional tests enforce CSP; only
  WebKit's screenshot captures use a separate CSP-bypassed context.
- Production Vite build and gzip/hash/manifest checks retain the 384 KiB raw
  and 128 KiB packaged growth guards. Host fixtures, Simulator, snapshot APIs
  and tab coordination remain excluded from embedded output.

Final device assets occupy 380,338 raw bytes and 113,143 gzip bytes. The
package including its manifest is 116,428 bytes (113.7 KiB).

The first aggregate run exposed the stale wording assertion and a runner
setting that incorrectly started the animation test with reduced motion.
Those test issues were corrected; the animation evaluator was rerun in all
three engines, including its explicit reduced-motion assertions. Final totals
include the successful reruns. Reports are under ignored `.local/`.

## Boundaries retained

No hardware or LAN controller was contacted, no panel image was flashed, and
no network interface or commissioning state was changed. The SPA remains an
offline preview. Real authentication, transport, native rendering, board
capacity and firmware installation remain unimplemented or unqualified.
Repository visibility stays private; merging does not enable Pages or any
publishing workflow. Generated previews, local profiles, test artifacts and
dependency installations remain outside Git.
