# Strict TypeScript migration validation

Recorded 27 October 2026 against `codex/strict-typescript`, based on `43f5286`.
These are local offline software checks on Windows with Node 24.22.1,
TypeScript 6.0.3, Vite 8.3.5 and Playwright 1.62.1.

## Scope

The SPA, Simulator, guide browser script, Vite configuration and host tools now
use strict TypeScript. Shared types cover configuration, cues, capabilities,
telemetry, protected dispatch and preview state. Runtime validation remains at
storage, import, form and cross-tab boundaries. Existing JavaScript regression
fixtures continue to exercise malformed runtime input.

The source audit found no `any` annotations, `as any`, `@ts-ignore` or
`@ts-nocheck` in application or tooling code. Compile-only contracts use
`@ts-expect-error` to verify rejected values. Build and unit-test commands require
all three type-check configurations to pass.

The migration also preserves module paths during embedded class compaction and
the existing handling of missing or noncanonical translation placeholders.
Catalog contents and saved configuration keys were retained.

## Final full run

`npm run test:all` completed successfully at 01:12 UTC. It rebuilt both Vite
targets and the guide before testing, with focused-run overrides disabled.

| Check | Result |
| --- | --- |
| Strict browser, tool and compile-only contract checks | Passed |
| Locale key, duplicate and placeholder checks | 866 messages across all three catalogs |
| Node unit tests | 67 passed, zero failed or skipped |
| Browser behavior | 102 evaluator runs, 2,406 assertions, zero errors |
| SPA responsive checks | 4,752 layouts and 366 interaction checks, zero failures |
| Simulator responsive checks | 99 additional layouts, zero failures |
| Guide checks | 11 pages, 396 layouts and 24 interaction flows, zero errors |
| Embedded hashes, decompression, content and byte guards | Passed |
| Dependency audit | Zero reported vulnerabilities |
| Git whitespace checks | Passed |

Browser versions were Chromium 151.0.7922.34, Firefox 153.0 and WebKit 26.5.
Both host and embedded builds were exercised in every engine. Responsive checks
covered all three interface languages, portrait and landscape sizes, and the
optional panel preview. Guide checks covered light and dark themes. The existing
WebKit screenshot-only CSP bypass remains limited to image capture; functional
guide checks enforce the CSP.

## Embedded size

The baseline was built from the same checkout before migration.

| Measure | JavaScript baseline | TypeScript migration | Change |
| --- | ---: | ---: | ---: |
| Raw device assets | 380,295 bytes | 380,230 bytes | -65 bytes |
| Gzip device assets | 113,132 bytes | 113,147 bytes | +15 bytes |
| Gzip assets plus manifest | 116,417 bytes | 116,432 bytes | +15 bytes |

The final package is 113.7 KiB, within the unchanged 128 KiB compressed storage
budget and 384 KiB raw asset budget. Compiler code, declarations, source maps,
source files and Simulator tooling are excluded from the embedded package.
These budgets are not a measured firmware partition.

## Isolation and evidence

The suite used its own disposable loopback previews and headless browser
contexts. Both full runs closed their previews. Independent cleanup checks found
all 44 recorded final-run process identities absent, no active suite root, and no
listeners on the four preview ports used by the two runs. Existing user preview
servers and tabs were not used.

Logs, reports and cleanup evidence remain untracked under
`.local/ts-migration/`, `.local/browser-tests/`, `.local/responsive/` and
`.local/guide-tests/`. No controller traffic, native desktop automation, firmware
flashing or network changes were performed. This does not qualify native
touchscreen firmware or physical output.
