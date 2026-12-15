# Contributing

Start with the [plan](docs/PLAN.md) and [backlog](docs/BACKLOG.md). There is no supported firmware build yet. The most useful first contribution is exact board information with a reproducible vendor-example build.

For a hardware report, include model, PCB revision, framework/library versions, display/touch/Ethernet parts and what you actually observed. Remove serial numbers, MAC addresses, credentials and private network details before posting.

For code contributions, propose a bounded change with tests for its behaviour. Keep board pins and drivers separate from protocol, configuration and presentation policy. Explain any reused source and preserve its license. Comment non-obvious timing, resource and protocol decisions; avoid comments that merely repeat the code.

Test with fake controllers first. Use real controllers only with the operator's permission and a documented sequence. Never add automatic output actions on boot, discovery, reconnect, configuration save or preview. A timeout must not trigger a blind write retry.

Pull requests should state what changed, how it was verified and what remains unverified. Compilation is not hardware qualification. Keep changes to this repository; changes to sibling Community Labs projects require their own review.

For user-guide changes, edit the Markdown in `docs/guide/` and follow the [guide build and browser checks](docs-site/README.md). Keep installation instructions aligned with the actual release status. Do not enable public hosting as part of a documentation change.

Keep user instructions focused on actions and visible outcomes. Put SDK/pin/flash details, hardware qualification, protocol contracts and test evidence in the [developer documentation](docs/developer/README.md). Retain a clear firmware-availability notice in the user guide until an installable release exists.

Example-device creation belongs only in Simulator. Before release, verify the device package contains no host fixtures. Follow [mock-device creation and removal](docs/MOCK-DEVICE-CREATION.md) and the [merge audit](docs/CODE-AUDIT-2026-10-25.md).

Run `npm test`, `npm run build` and `npm run check:assets`. Browser evaluators use `npm run test:browser` against disposable loopback previews on ports 4173 and 4174. Install Playwright and its Chromium, Firefox and WebKit browsers separately; set `PLAYWRIGHT_MODULE` if that package is outside Node's normal module lookup. `BROWSERS` selects engines and `TEST_FILES` selects comma-separated evaluator filenames. The default run covers all primary evaluators and their reload companions. Reports go to ignored `.local/browser-tests/`. Never run fixture evaluators in an owner's browser profile or against hardware.
