# SPA wording and Simulator separation

25 October 2026. These checks use disposable browser contexts, local example
controllers and Vite production builds. No hardware was contacted.

## Changes

- Shorter setup instructions, field help, connection messages and update states
  in English (US), French Beta and Spanish Beta. Stable translation keys,
  user labels, media filenames and stored state values remain intact.
- One preview ribbon replaces repeated simulation badges and engineering
  explanations in device pages. Operational restrictions, confirmations and
  network recovery instructions remain visible where needed.
- Example-controller creation is available only in Simulator. The SPA retains
  finding controllers, explicit adoption, configuration and its optional panel
  preview. Fixture handlers require the Simulator surface as well as the host
  build flag.
- Simulator contains firmware health/rollback choices, selected-file SHA-256,
  the bounded activity log and collapsed implementation notes. File bytes,
  passcode verifiers and administrator sessions are not broadcast.
- A delayed editor runtime snapshot cannot overwrite Simulator fixture
  identities. Browser auditing exposed this during controller creation in
  WebKit; the regression test now exercises creation from Simulator and checks
  both tabs before discovery and adoption.
- The embedded preview completes a successful simulated update without a
  Simulator-only health prompt. This prevents a stuck preview lock and does
  not substitute for production firmware validation or rollback.

## Checks

`npm test` passes 65 Node tests. Catalog checks cover 866 messages in each of
the three languages. `npm run build` and `npm run check:assets` pass with the
existing limits unchanged:

| Measure | Bytes |
| --- | ---: |
| Raw device assets | 380,227 |
| Gzip device assets | 113,127 |
| Embedded package including manifest | 116,412 (113.7 KiB) |
| Embedded growth limit | 131,072 (128 KiB) |

The package includes the SPA, optional panel preview, all language catalogs,
logos and license notices. It excludes Simulator, its creator, the host
snapshot API and cross-tab coordination.

`tests/mock-spa-preview-evaluate.js` checks all twelve routes for misplaced
fixtures and engineering copy, rejects fixture mutations from the SPA, creates
and adopts a controller through the two-tab workflow, and checks output
preservation, update completion, activity mirroring and localization.
`tests/mock-embedded-preview-evaluate.js` checks the actual embedded build
without a host API, including update completion and settings preservation.
The existing workspace, audit, firmware, localization, network, color, venue,
media-protection and diagnostics evaluators cover the affected behavior.
All twelve evaluators pass in Chromium, Firefox and WebKit, totaling 36 runs
and 1,152 assertions, with no reported page errors.

The responsive runner checks both builds in Chromium 151.0.7922.34, Firefox
153.0 and WebKit 26.5. Its eleven sizes range from 320 x 568 to 1440 x 900,
including phone portrait and landscape. All twelve routes, three languages and
both panel-preview states total 4,752 layout combinations, plus 99 Simulator
layouts and 366 interaction checks. No overflow, runtime error or unexpected
external request was reported. Desktop and phone screenshots were also
reviewed. The guide's two web screenshots were regenerated from example data.

These are browser checks. Physical touch behavior, native LCD performance,
board storage/heap fit, real authentication, network transport and firmware
installation remain outside this evidence.
