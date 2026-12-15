# Responsive browser and translation checks

Checked 24 October 2026 against offline Vite production previews. Every browser
used a disposable context and local fixtures. No hardware was contacted.

## Changes

- Explicit SPA grid placement fixes editors appearing in the navigation column
  at tablet and landscape widths. The optional preview keeps its logical
  480 by 480 layout and scales to available width.
- Cards, headings, field grids and dialog actions reflow. Dialogs have a viewport
  height limit and can scroll vertically in short windows.
- The save bar reserves its measured height, including wrapping and safe-area
  padding. Touch controls have larger hit areas; form text uses 16 pixels on
  narrow screens or coarse-pointer devices.
- Phone navigation remains available while scrolling. Short vertical menus
  scroll within their available height. Page changes start at the top.
  Simulator columns stack on smaller windows.
- The fixed panel More page allows enough help-text space for Firefox metrics.
- French and Spanish now cover auto-lock durations, explicit W/X assignments,
  color validation, diagnostics status, connection warnings and controller-list
  playback modes. User labels, filenames and stored mapping values stay verbatim.
  There are 844 messages per catalog; duplicate keys are rejected. Both languages
  retain Beta status.

## Coverage and results

Playwright 1.62.1 on Windows, headless, with touch-capable responsive contexts:

| Browser | Observed version |
| --- | --- |
| Chromium | 151.0.7922.34 |
| Installed Chrome | 155.0.8059.85 |
| Installed Edge | 155.0.4283.62 |
| Firefox | 153.0 |
| WebKit | 26.5 |

Viewports in CSS pixels: 320x568, 360x640, 390x844, 430x932, 568x320, 640x360,
844x390, 932x430, 768x1024, 1024x768 and 1440x900.

The complete initial sweep passed 7,920 page-layout states: 12 routes, 11 sizes,
three languages, preview shown/hidden, host and embedded builds, and five
browsers. Checks cover horizontal overflow, usable editor width, button clipping,
footer clearance and preview bounds/dimensions. Uncaught page errors: zero.

After the final navigation, warning-translation and More-footer corrections,
the five browsers passed 610 interaction checks across both builds and 165
Simulator layout states. These exercise real navigation clicks in both
orientations, translated choices, shared touchscreen language selection, restart
confirmation cancellation, network confirmation/rollback, invalid-IP rejection
and retaining a draft through rotation. Page errors and external requests: zero.
The 7,920-state sweep was not repeated after those bounded final changes; the
follow-up exercised the affected behavior.

Final targeted evaluators passed in Chromium, Firefox and WebKit:

| Evaluator under tests/ | Checks per engine |
| --- | ---: |
| mock-technical-localization-evaluate.js | 80 |
| mock-localization-evaluate.js | 27 |
| mock-colour-page-evaluate.js | 30 |
| mock-network-validation-evaluate.js | 28 |
| mock-venue-operation-evaluate.js | 34 |

This totals 597 targeted checks. All 65 Node tests, the production build and
asset verification passed. Unrelated browser suites were not rerun.

Ten device assets total 376,804 raw bytes, 111,654 gzip bytes and 114,939 bytes
including the manifest (112.2 KiB, within the 128 KiB guard). Manifest SHA-256:
`a48793690dc562f7ab0a1f2a0642dfac238cebe384b12743b20aa21c476375cd`.
This measures assets, not actual board flash capacity or firmware suitability.

## Reproducing

Run `npm run build`. Keep the host production preview on loopback port 4173.
In another terminal, start
`node node_modules/vite/bin/vite.js preview --mode embedded --port 4174`.
Playwright and browser binaries are external host test dependencies. Make the
package available to Node or set `PLAYWRIGHT_MODULE` to its installed directory.

`npm run test:responsive` defaults to Chromium, Firefox and WebKit. Set
`BROWSERS=chromium,firefox,webkit,chrome,edge` to include installed Chrome/Edge.
`RESPONSIVE_INTERACTIONS_ONLY=1` runs the shorter follow-up. Custom loopback
preview addresses can use `MOCK_URL` and `DEVICE_URL`.

Reports and screenshots are stored in ignored `.local/responsive/` files:
`report.json` for a full run and `report-interactions.json` for the follow-up.
Failures or page errors produce a nonzero exit. WebKit navigation is paced below
its observed history-mutation limit. No test package enters the device assets.

## Limits

These are emulated viewport and browser-engine checks. Actual iOS Safari,
Android Chrome, on-screen keyboards, device safe areas, browser chrome, native
LCD rendering and physical touch still need real-device review. WebKit on
Windows is not the Safari application on an iPhone. Web configuration can scroll
vertically; the fixed panel retains its existing list-only scrolling rules.
