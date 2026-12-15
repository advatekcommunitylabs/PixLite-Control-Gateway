# TypeScript boundary cleanup

Validated 29 October 2026, based on migration commit `2ccf300`.

## Changes

- Extracted pure Ethernet defaults, address validation and credential-free
  backup projection into `mock/network.ts`. Existing model entry points remain
  compatible. Network validation narrows unknown records instead of asserting
  that imported data already satisfies the Network type.
- Rejected inherited object properties such as `toString` and `constructor`
  when validating network field names.
- Added a typed local preview-message envelope and a pure parser. Missing,
  cyclic, bigint and oversized state payloads no longer escape the message
  handler as serialization errors or register peers before validation.
  Snapshot contents still require validation by the receiving adapter.
- Replaced the double cast in display appearance projection with an explicit
  whitelist, preserving removal of injected fields from backups. Reused the
  model's record validator instead of maintaining a duplicate definition.
- Added eight runtime regression tests and a compile-only contract proving that
  accepting a preview envelope does not give its unknown payload a trusted type.

No dependencies were added. Saved configuration keys, Ethernet behavior for
valid profiles and the host/device build split are preserved. Separate pending
UI changes were excluded from this revision.

## Validation

`npm run test:all` completed with exit code 0 using Node 24.22.1,
TypeScript 6.0.3, Vite 8.3.5 and Playwright 1.62.1.

| Check | Result |
| --- | --- |
| Strict browser, tooling and compile-only type configurations | Passed |
| Unit tests | 75 passed, no failures or skips |
| Locale checks | 866 messages across three catalogs |
| Chromium, Firefox and WebKit behavior | 102 evaluator runs, 2,406 assertions, zero errors |
| SPA responsive layouts | 4,752, zero failures |
| Simulator layouts | 99, zero failures |
| Responsive interactions | 366, zero failures |
| Guide checks across all three engines | 396 layouts and 24 interaction flows |
| Embedded packaging, hashes and byte limits | Passed |

The embedded package contains 116,588 bytes including its manifest
(113.9 KiB within the unchanged 128 KiB budget). The raw device assets are
380,436 bytes, within the unchanged 384 KiB raw budget.

The suite built and exercised isolated host and embedded previews and closed
them normally. Detailed reports remain untracked under `.local/`.

These are offline software checks. They do not establish panel firmware,
physical touch/display behavior, controller integration or lighting output
qualification. No live device operations were performed.
