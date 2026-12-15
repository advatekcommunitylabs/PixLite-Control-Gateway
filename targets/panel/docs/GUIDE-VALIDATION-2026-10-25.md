# Private guide validation, 25 October 2026

The getting-started website follows the Contact Trigger documentation shell at
commit `37b428909523bf1570f83423e1d005cb2b6b33bc`. It adds ten user-guide pages,
four screenshots from disposable offline examples, local print/download tools
and a copy of the production host preview. No SPA implementation was changed.

## Checks

- `npm run build:guide`: production Vite host and embedded builds, package
  verification, and ten generated guide pages passed.
- `npm test`: all 65 Node tests passed. Catalog checks covered 844 messages
  across English (US), French Beta and Spanish Beta.
- `npm run check:assets`: ten embedded assets passed gzip/integrity checks,
  totaling 376,804 raw bytes, 111,654 gzip bytes and 114,939 bytes including the
  manifest (112.2 KiB against the existing 128 KiB guard).
- `npm run check:guide`: ten pages passed local generated-link checks.
- `npm run test:guide`: all three browser engines passed the matrix below on
  a GitHub-style project subpath served only on loopback.
- `git diff --check`: passed. The new guide sources contain no em dash or en
  dash characters.

| Browser engine | Version | Page/theme/size combinations | Interaction flows |
| --- | --- | --- | --- |
| Chromium | 151.0.7922.34 | 120 | 8 |
| Firefox | 153.0 | 120 | 8 |
| WebKit | 26.5 | 120 | 8 |

Each engine checks ten routes in both themes at 320 × 568, 390 × 844,
568 × 320, 844 × 390, 768 × 1024 and 1440 × 900. Checks cover horizontal
overflow, loaded images, contents anchors, review notices and console errors.
Interaction flows cover mobile navigation, persistent theme selection, print
invocation and layout, Markdown download, the bundled Simulator/web sign-in,
zero output after setup and denied-storage fallback.

Functional checks enforce the site's Content Security Policy. WebKit screenshot
capture itself produced two inline-style policy errors. Only its separate
review-image context bypasses CSP; functional checks do not. The emitted site
policy was not relaxed. Desktop and phone review images were inspected.

## Privacy and limits

GitHub readback confirmed the repository remains private and the organization
plan is Free. No Pages site is configured, no publishing workflow was added,
and the local preview binds to `127.0.0.1:4180`. Privately published GitHub Pages
requires Enterprise Cloud; see [build and privacy](../docs-site/README.md).

No firmware, board settings or flashing offsets were invented. The guide marks
installation as unavailable until exact-board qualification and a firmware
release exist. Supplier price, stock and conformity documents were not verified.
No real devices were contacted by this work. Browser checks do not establish
physical phone behavior, installed Safari behavior, hardware operation,
conformity, native firmware or private hosted-site access control.

## Hardware image and topology follow-up

Added front/rear supplier product images as local 800-pixel WebP assets
(30,790 and 17,874 bytes) with source URLs, original/derived hashes and a
separate copyright notice. Added original desktop and narrow-screen SVG
diagrams showing panel to PoE switch to A4-S, with a separate A4-S DC supply.
Panel PoE compatibility remains explicitly unverified. The A4-S power input
was checked against Advatek's official product specification.

Repeated the Vite build, package guard, generated-link check and full guide
browser matrix above after this change: all 360 layout combinations and 24
interaction flows passed. The browser test server now serves SVG with its
correct MIME type, matching the local preview server. The first run exposed
that test-server omission before it was corrected. Desktop and phone image
loading and responsive diagram selection also passed targeted checks.
The embedded asset totals remain unchanged. No hardware access or publishing
was performed; the repository remains private.

## Installation-workflow follow-up

Expanded Flashing and first boot with the conditional initial-install workflow,
board/release settings table, first-boot setup, troubleshooting and later web
updates. Linked it from Hardware and Guide home, retained the front/rear images,
and added a small supplier rear-view reference to the installation page.
Portworld and Espressif sources were read on 25 October 2026. No exact-board
SDK, flash map, download-mode sequence or project firmware was obtained. The
user confirmed only the listing was supplied, so the guide explicitly remains
unqualified and contains no invented write command or offset.

Repeated the production build, asset guard, generated-link check and all 360
guide layout combinations plus 24 interaction flows across the same three
browser engines. All passed. Reviewed current hardware and installation pages.
No physical flashing, service-port access or hardware validation was performed.

## Multiple-controller diagram follow-up

Replaced the A4-S-specific topology with desktop and phone diagrams showing
Ethernet branches from the switch to multiple generic PixLite Mk3 controllers.
Removed the model-specific DC supply box and voltage range. Power guidance now
refers to each controller's own manual; conditional PoE remains on the panel
connection only. Updated asset names, alternative text and image notes.
The generated-site link check and unchanged embedded asset guard pass. Targeted
desktop/phone checks confirm loaded images, responsive diagram selection and
no phone-width overflow. Both diagrams were visually reviewed. The full browser
matrix above remains the prior checkpoint and was not repeated for this SVG edit.

## User-guide editorial revision

Reworked all ten guide pages around user tasks and visible controls. Guide
source length changed from approximately 5,003 to 3,141 whitespace-separated
words. Replaced repeated engineering caveats with a short shared browser-preview
and firmware-availability notice. Retained operating details that users need:
shared administrator access, screen-unlock access, the network confirmation
window, media storage, relevant-control restrictions, protected actions,
intensity behavior and update availability.

Moved the detailed conditional flashing workflow to
[Installation readiness](developer/INSTALLATION-READINESS.md). Added a
[developer index](developer/README.md) and
[implementation notes](developer/GUIDE-IMPLEMENTATION-NOTES.md) covering the
connection timings, capability guards, media deletion handling, sessions,
language persistence and preview/build boundaries. These developer sources are
not included in the guide page manifest. Checked 45 developer-document links.

The production build, embedded asset guard, ten-page generated-link check and
all 360 layout combinations plus 24 interaction flows passed across Chromium,
Firefox and WebKit at the versions recorded above. Desktop and phone review
images were inspected. The embedded package and manifest hash remain unchanged.
No SPA behavior, hardware support, device communication or publishing changed.

## Initial installation and later updates draft

Expanded the initial installation guide into a one-time IDE workflow, first
boot/web sign-in and an optional first application update. Added a separate
[Later updates](guide/updates.md) page for the Ethernet file-update workflow,
including backup, matching-file selection, restart/version checks, migration
notes and recovery. Maintenance, navigation and guide links point to those
pages. The generated guide now contains eleven pages.

Both workflows are explicitly drafts. No initial firmware package, board
profile, IDE project filename, service pinout or flash address is supplied.
The developer readiness document holds the missing release values and a
conditional Arduino IDE 2 walkthrough, informed by current official Arduino
and Espressif documentation. Citing those sources does not qualify the panel
or select its toolchain. No fabricated IDE or device-update screenshots were added.

`npm run build:guide`, `npm run check:guide` and `npm run check:assets` passed.
The eleven-page guide passes 396 page/theme/viewport combinations and 24
interaction flows across Chromium, Firefox and WebKit, with no reported
runtime errors or external runtime requests. Initial-installation and update
pages were visually checked at desktop and phone widths in a disposable
loopback-only browser. Screenshots and reports remain under ignored `.local/`.

Guide assets remain outside the embedded SPA package, which still passes the
128 KiB growth guard. No SPA source, firmware, board configuration or device
state was changed. No controller traffic or native desktop input was used;
the shared hardware remains available to its current owner. The draft is
prepared locally for review, without publishing a site or firmware release.
