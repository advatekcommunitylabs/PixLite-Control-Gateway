# TypeScript development

The browser application, Simulator, guide behavior, Vite configuration and host
tools use strict TypeScript. The runtime remains a framework-free, offline
JavaScript bundle built by Vite. No compiler or type declarations ship on the
device.

See the [migration validation record](TYPESCRIPT-VALIDATION-2026-10-27.md) for
the full test results and before/after embedded sizes.
The subsequent [boundary cleanup record](DEBT-CLEANUP-2026-10-29.md) covers
network policy extraction, preview-message validation and their regression tests.

## Checks

```powershell
npm ci --ignore-scripts
npm run typecheck
npm test
npm run test:all
```

Run `npm run test:usb` for the Touch Panel installer checks in Chromium or
`npm run test:usb -- --edge` for Microsoft Edge. The suite substitutes an
in-memory USB port and test-signed files. It checks that unplugging during
inspection or before Install clears approval on the update, factory and
recovery pages. It cannot verify a physical write, boot or recovery.

The complete suite builds both Vite targets and the guide, checks all locales,
unit tests, asset limits and guide links, then runs the browser, responsive and
guide suites in Chromium, Firefox and WebKit. It starts and closes its own
loopback preview servers on disposable ports. Existing preview tabs and servers
are not used. Browser binaries must be installed separately with
`npx playwright install chromium firefox webkit`; the driver is pinned as a
development dependency. It then runs `npm run test:installed` against a fresh
private installed bundle, with all device traffic intercepted. The installed
matrix records before/after source digests and runs every fixture without
inherited engine or viewport filters. Native compilation and physical tests
remain separate. `PLAYWRIGHT_MODULE` can select a compatible existing
host installation.

Node 22.12 or later is still required. Package scripts use Node's explicit
`--experimental-strip-types` flag so the same tooling commands work on the
supported Node 22 baseline. Node strips types for host execution; it does not
check them. `npm run typecheck` runs the pinned TypeScript compiler separately,
and both `npm test` and `npm run build` require that check to pass.

## Boundaries

- `tsconfig.json` checks the browser/guide source with browser libraries only.
- `tsconfig.tools.json` checks the Node build, packaging and browser-test tools.
- `tsconfig.type-tests.json` checks positive and deliberately invalid API/type
  contracts. Its expected-error comments are negative tests, not application
  suppressions.
- All three use strict checking, no emit and erasable syntax. Do not disable
  strict options, introduce `any` or suppress application errors to pass a build.
- Shared configuration, cues, controller capabilities, telemetry, protected
  dispatch and preview snapshots are defined in `mock/types.ts`. Generated DOM
  attributes are described separately in `mock/dom.ts`.
- Pure Ethernet defaults, address validation and backup field projection live
  in `mock/network.ts`. The model keeps its existing public API and delegates to
  that module, so UI, diagnostics and import checks share one policy.
- `mock/preview-message.ts` validates local cross-tab message envelopes before
  the bridge tracks peers or forwards state. Snapshot payloads remain `unknown`
  until the receiving adapter validates them. Missing, unserializable or
  oversized state payloads are ignored without interrupting later messages;
  this is not authentication.

JSON imports, persisted settings and cross-tab messages still require their
existing runtime checks. Inspection views and DOM presence assertions record the
old application's assumptions; they are not authentication or input validation.
Draft form fields enter through a narrow assignment helper and are validated
before commit. TypeScript cannot verify a device response or make a mock
hardware-qualified.

Existing JavaScript browser evaluators and negative-input unit fixtures remain
runtime regression inputs. Their runners are strict TypeScript; the fixture
values intentionally include malformed data. The model is imported as a typed
module by compile-only tests and through Node's type stripping by the unit suite.

## Embedded assets

Vite strips types, minifies the application and preserves the existing host /
device split. The guide builder strips its small browser script before writing
`assets/docs.js`. The TypeScript compiler, Node/Playwright types, test runners,
source files, source maps and Simulator remain outside embedded assets.

The asset packer enforces 384 KiB raw for the offline build, 420 KiB raw for
the installed workspace, and 128 KiB stored including the manifest for both.
See [web assets](WEB-ASSETS.md). Those limits are
repository budgets, not a measured hardware partition.
