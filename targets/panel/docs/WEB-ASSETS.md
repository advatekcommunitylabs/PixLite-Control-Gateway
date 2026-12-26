# Compact web asset build

Use the pinned Vite production build for review and embedded web asset delivery. The browser mock remains offline and simulated. Vite runs on the development computer, not on the ESP32. These assets do not implement native LCD rendering, ADAR, device transport or firmware.

## Build and assess

Node 22.12 or later is required by this repository; Node 24.18.0 was used for the recorded build. Install the exact lockfile dependencies once, then build and preview:

Source and host tools now use strict TypeScript. Build and unit-test scripts run
the separate type checker before execution. Type annotations are not shipped;
the existing byte guards still apply. See [TypeScript development](TYPESCRIPT.md).

```powershell
npm ci --ignore-scripts
npm run build
npm run preview
```

Open `http://127.0.0.1:4173/`. The preview binds only to `127.0.0.1` and fails if that port is occupied. It serves the built files without a development client or HMR connection. No account, CDN or runtime internet access is needed. The first dependency installation needs package-registry access unless already cached.

Use the Vite build for assessment. Browser storage belongs to each origin. Use the same hostname and port for the SPA and Simulator so their local preview state can be shared.

## Output

| Directory | Contents |
| --- | --- |
| `dist/web/` | Host review SPA and Simulator HTML entries, shared application/CSS/logos, plus separate Simulator (including its creator) and local tab-coordination chunks |
| `dist/device/` | Device SPA with optional touchscreen preview, one application JavaScript bundle, two lazy-loaded language catalogs, one CSS file, three complete notices in `licenses/notices.txt` and two WebP logos |
| `dist/embedded/` | Gzip versions of the device files and `asset-manifest.json`; no raw duplicates |

The default SPA opens at `/index.html#/overview`. Open `/simulator.html` in a separate tab for virtual controller creation and fault fixtures. The optional panel preview remains in the SPA. See [web workspace](WEB-WORKSPACE.md). The SPA does not load the creator module. The embedded build excludes Simulator, its creator, BroadcastChannel coordination and the host snapshot API. The asset verifier rejects these host tools in the device package. Run `npx vite preview --mode embedded --port 4174` to review the actual device build locally.

Vite 8.3.5 is pinned in package.json and package-lock.json. Relative asset URLs, no source maps, no public source folder copying, one CSS bundle and disabled module-preload polyfill keep the output bounded. There are no browser framework or font dependencies. Existing SVG PrimeIcons are bundled as the selected subset, with their MIT notice retained. Both JavaScript and CSS are minified.

The installed panel build groups the language catalogs into one file to share compression. It decodes and caches French and Spanish only when selected, without a second request for that file. Preview builds still load each optional catalog separately. The firmware serves the built-in Labs screensaver preview from the same firmware image as the LCD artwork.

The Node packaging step compares level-9 zlib gzip with build-only `@gfx/zopfli` 1.0.15 (15 iterations) and stores the smaller standard gzip stream. Its WebAssembly compressor runs on the build host and is not included in the browser or embedded assets. Packaging verifies every decompressed file against the production bytes and SHA-256 hash, and rejects unexpected files or missing license notices. It records MIME type, gzip encoding, route, cache policy and byte sizes for every asset. Rebuilds replace only the generated output folders. dist/ and node_modules/ remain ignored by Git.

## Storage guard

Recorded 25 October 2026, after the SPA wording and Simulator separation changes:

| Measure | Bytes |
| --- | ---: |
| Raw assets, including licenses | 380,338 |
| Gzip assets, including licenses | 113,143 |
| Embedded package, including manifest | 116,428 (113.7 KiB) |

The ordinary embedded build fails above 384 KiB of raw assets. The installed workspace allows 420 KiB to include authenticated controller Colour controls, their preview and the installed Ethernet trial/reconnect editor. The Ethernet increment measured 418,444 raw bytes and 127,002 stored bytes including its manifest. Both builds retain the 128 KiB limit for gzip assets plus manifest. The native embedder applies the same 420 KiB raw and 128 KiB stored limits. These are repository growth guards, not a measured flash partition or a hardware capacity claim. Filesystem allocation, firmware, OTA slots, configuration, passcode storage and uploaded artwork require additional space and are excluded. Confirm actual board flash and partitioning before integrating the package.

Recheck an existing package without changing it:

```powershell
npm run check:assets
```

## Future embedded HTTP integration

Copy the contents of dist/embedded/ into the chosen firmware asset store, keeping the manifest paths. Map `/` to `/index.html`. Serve each logical route from its stored .gz file with its original Content-Type and `Content-Encoding: gzip`; do not expose gzip bytes as an ordinary JavaScript or CSS response. The manifest also specifies `Vary: Accept-Encoding`, no-cache for HTML and license routes, and immutable caching for content-hashed assets. If a client cannot accept gzip, use the raw dist/device/ alternative or reject that request explicitly. Do not copy the host review build onto the device.

This is an asset/header contract, not an implemented embedded HTTP server or filesystem image. The Vite preview validates the raw production assets; the packaging verifier validates gzip round trips and manifest integrity. Actual device serving, partitions and power-loss/update behaviour remain unverified. Keep the mock's simulation labelling until real transport and authentication exist.

## Current verification

The [25 October merge audit](CODE-AUDIT-2026-10-25.md) records the current full
browser suite, dependency review and session-boundary fixes. Checkpoints below
are historical results for their individual revisions.

The AV terminology revision passes 65 Node tests and 349 targeted browser checks across 11 evaluator files. All three catalogs pass parity checks for 837 messages. Production package and hash checks pass. The previous full-workspace checkpoint below remains historical evidence; unrelated evaluator suites were not rerun for this wording revision. See [translation glossary](TRANSLATION-GLOSSARY.md).

The earlier localization and diagnostics checkpoint passed 64 Node tests, 635 browser checks across 31 evaluator files, catalog parity for 809 messages, and production gzip/hash/manifest checks. This includes the compacted embedded SPA, French local admin selection, Spanish header selection and a 390-pixel SPA layout. See [localization validation](LOCALIZATION-VALIDATION-2026-10-24.md).

## Pre-localization audit

The 24 October audit passes 61 Node tests and 590 browser checks, including the actual compacted device build and 390-pixel scene-list layout. Byte/hash/gzip checks pass. The verifier rejects malformed header metadata, duplicate entries, incorrect hashes and incorrect totals with nonzero exit status. See [audit record](CODE-AUDIT-2026-10-24.md).

Helper aliases now rewrite explicit model API accesses and export keys only. Stored fields and ordinary text such as "restore the previous network" are preserved. Module paths are excluded from presentation token replacement. Inline PrimeIcons retain their path geometry while dropping unused groups and metadata. The raw growth guard has only 17 bytes of headroom at this checkpoint. This is a repository limit, not a measured board limit.

## Historical verification and references

The per-file protection and menu revision passes 54 model tests and 200 targeted browser checks, including 31 on the actual embedded build. Both storage guards, gzip/hash round trips and host-tool exclusion checks pass. The package verifier also rejects a deliberately corrupted generated manifest with a nonzero exit status. The corruption test restores the original bytes. Unrelated suites were not rerun.

The applicability revision passes 195 targeted browser checks (89 core, 31 protection/palette, 30 colour, 18 applicability and 27 embedded SPA) and 50 model tests. Unrelated browser suites were not rerun. Disabled-state styling and applicability guards are checked on the actual compacted embedded build. Both storage guards remain unchanged.

The shared-admin and cue revision passes 499 browser checks: 414 existing checks, 35 workspace checks, 27 admin/cue checks and 23 actual embedded-build checks. All 50 model tests pass. The embedded SPA also fits all 13 routes at 390 pixels with preview open and closed. Source/host identifiers stay readable; the embedded build consistently shortens presentation class and ID names and selected private helper identifiers, preserving protocol filenames, configuration keys and data attributes. Storage guards remain unchanged.

The workspace revision passes all 414 existing browser checks, 34 new SPA/cross-tab checks and 48 model tests. Eighteen direct checks on the actual embedded build confirm all routes, preview availability, offline resources and exclusion of host tools. SPA route layouts were checked at 390 pixels with preview both open and closed. Build, gzip/hash verification and host-tool exclusion checks pass. Device storage, runtime memory and transport remain unqualified.

The equal-voltage sizing revision passes 58 browser checks: 24 monitoring checks and 34 venue-operation checks. Equal known raw voltages share one value; differing or unknown readings remain separately labelled. Numeric voltage text matches current and power, and both layouts fit the fixed panel. The browser suite contains 414 checks; unrelated suites were not rerun for this revision.

The voltage-box revision passes 144 browser checks: 21 monitoring/load-bar checks, 34 venue-operation checks and 89 main checks. Bank voltages remain distinct and unavailable data stays explicit. Unsupported profiles have no monitoring readings or device action. The browser suite contains 411 checks; unrelated suites were not rerun for this revision.

The panel hex-field removal passes 119 browser checks: 30 colour-page checks and 89 main checks. Web hex entry remains available, and RGB/RGBW/RGBCCT panel controls retain fixed layout and touch targets. The browser suite contains 406 checks; unrelated suites were not rerun for this revision.

The wider load-bar revision passes 50 browser checks: 16 load-bar checks and 34 venue-operation checks. Bars are 144 x 10 logical pixels and change green/amber/red at 70%/90% of the 7 A display scale, with missing-data and fault labels preserved. The browser suite contains 405 checks; unrelated suites were not rerun for this revision.

The monitoring load-bar revision passes 135 browser checks: 12 new load-bar checks, 34 venue-operation checks and 89 main checks. Four-port monitoring fits without paging or scrolling; larger controllers retain readable pages. The browser suite contains 401 checks; unrelated suites were not rerun for this revision.

The primary-button hover correction was checked directly in the production preview: selected panel buttons and web primary actions retain their accent fill and readable label, hover adds an inset edge, and disabled actions receive no hover highlight. A dark custom accent with white text retains the same colours. This CSS-only change did not rerun interaction suites.

The network validation revision passes 107 browser checks (28 targeted validation, 31 panel networking/reload, 28 administrator/reload and 20 setup/reload) and 48 model tests. Invalid entries are rejected at field completion and complete-profile apply/confirmation/import boundaries. The browser suite now contains 389 checks; unrelated suites were not rerun for this revision. Live address conflict detection remains a firmware requirement, not a mock capability.

The glass admin keypad revision passes the 31 existing panel network/reload checks, including fixed layout, minimum touch size, wrong-code rejection, cooldown, admin session expiry and confirmation rollback. The browser glass enhancement has an opaque fallback and adds no runtime asset.

The setup presentation revision passes the 20 existing setup/reload checks. Direct browser observations confirm a fixed 480 x 480 layout, longest-IPv4 address fit, background movement with normal motion and no setup animations with reduced motion. Its two decorative loops use CSS and add no runtime assets.

The prior 324-check browser checkpoint passed against the minified production preview. The wake revision passed 89 main and 28 display/reload checks. The first-use revision passes 89 main checks, 20 setup/reload checks and 40 model tests. The startup revision passes 15 startup checks, 89 main checks, 28 display/reload checks and 20 setup/reload checks, for 152 browser checks, plus 40 model tests. The motion revision passes 72 existing connection, availability and protection checks, plus direct normal/reduced-motion observations. At that checkpoint, the browser suite contained 361 checks; unrelated suites were not rerun for this revision. No application console errors or warnings were observed in these runs. Resource observation shows local minified JavaScript, CSS and WebP logo assets; CSP retains `connect-src 'none'`.

Build options were checked against the [official Vite build reference](https://vite.dev/config/build-options) and [preview CLI reference](https://vite.dev/guide/cli#vite-preview) through Context7 on 23 October 2026. Package version and engine metadata were read from the npm registry. Physical panel and firmware verification remain separate from browser and byte-size checks.

The 12 November group-cue editor increases the installed raw guard by 4 KiB, from 416 to 420 KiB. The measured bundle is 429,417 raw bytes and 129,907 stored bytes including its manifest. The 128 KiB stored guard is unchanged. These numbers are build evidence only.
