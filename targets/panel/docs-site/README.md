# Guide website

The getting-started guide uses the same static documentation layout as
[Contact Trigger](https://github.com/advatekcommunitylabs/PixLite-Mk3-Contact-Trigger),
adapted from commit `37b428909523bf1570f83423e1d005cb2b6b33bc` under its MIT
license. The generator and stylesheet retain source attribution. This is a
separate output from the embedded SPA package.

The published-page sources are user instructions. Keep engineering and hardware
qualification details in [developer documentation](../docs/developer/README.md),
which is not part of `pages.json`. Preserve the short browser-preview and
firmware-availability notice when simplifying user copy.

## Private review

The user requested public repository visibility and a Community beta listing
on 14 November 2026, once the project is ready. Keep the repository private
until the [publication gates](../docs/developer/PUBLIC-BETA-READINESS.md) pass.
No Pages workflow, public site or deployment is enabled by that request. The organization is on GitHub Free as checked on
25 October 2026. [Privately published GitHub Pages sites require GitHub
Enterprise Cloud](https://docs.github.com/en/enterprise-cloud@latest/pages/getting-started-with-github-pages/changing-the-visibility-of-your-github-pages-site).
A private repository alone does not make a published Pages site private.

Use the loopback preview below while private Pages is unavailable. The
`noindex` marker is an indexing preference, not authentication. Do not upload
the generated output to a public host. A hosted-guide deployment remains a separate publishing action. Repository
visibility approval does not enable Pages, workflows or another hosting service.

## Build and review

Requires the Node version in `package.json`.

```powershell
npm ci --ignore-scripts
npm run build:guide
npm run check:guide
npm run preview:guide
```

Open `http://127.0.0.1:4180/`. The preview server binds only to `127.0.0.1`.
The guide links to its own production-built offline Simulator and web SPA.
These use mock devices and do not contact hardware. The original standalone
SPA preview can continue on port 4173.

- Guide sources: `docs/guide/`; page order: `docs-site/pages.json`.
- Site assets: `docs-site/docs.css` and `docs-site/docs.ts`.
- Output: `dist/guide/`, ignored by Git. Uses relative URLs compatible with a
  GitHub project-site path.
- `build:guide` first runs the existing Vite host and embedded builds and asset
  budget guard. Guide pages and screenshots are not added to embedded storage.
- `check:guide` renders to `.local/guide-check/` and verifies local link targets.
- Markdown downloads are the source page. Print / Save PDF prints that page.
- The guide is English (US). Its bundled SPA keeps English (US), French Beta
  and Spanish Beta. The current native LCD is English; browser language support
  does not establish complete native localization.

## Browser checks and screenshots

The optional test script uses an externally installed Playwright package and
its Chromium, Firefox and WebKit browsers. No browser tooling is bundled into
the site. Set `PLAYWRIGHT_MODULE` to the package directory if it is not available
through the normal Node module lookup, then run:

```powershell
npm run test:guide
```

The test serves a project-site subpath on loopback. It checks every page in the
manifest in both themes at phone portrait, phone landscape, tablet and desktop sizes, plus
navigation, downloads, printing, theme persistence and the bundled offline
preview. Results and review images go to ignored `.local/guide-tests/`.
All functional checks enforce the site's Content Security Policy. WebKit's
screenshot operation triggers an inline-style policy error, so only its two
review-image captures use a separate context with CSP bypass enabled. This
does not change the site policy or qualify screenshot capture as a security
check.

See the [25 October validation record](../docs/GUIDE-VALIDATION-2026-10-25.md)
for the recorded browser matrix and evidence limits.
The [14 November guide review](../docs/developer/GUIDE-STRUCTURE-2026-11-14.md)
records the current eleven-page structure, installer proposal and browser checks.

`tools/capture-guide.cts` regenerates the four guide screenshots from a fresh
offline example venue. It accepts `MOCK_URL` only for a loopback address and
uses the same external Playwright package. Start the production SPA preview on
port 4173 before running it. `captures.json` records source and image hashes.
Screenshots contain example names and simulated telemetry. Do not substitute
captures of a real installation, credentials or private network information.

The hardware guide uses original SVG identification and network drawings.
See [hardware illustration references](../docs/assets/guide/HARDWARE-NOTICE.md).

## Installation boundary

Release 84 has been installed and verified by USB on one Portworld YC-SM43P
using the 395HSD SDK profile. A reusable first-install package and complete
end-user web-update/recovery workflow remain unqualified. The guide leads with
the agreed browser USB installer and offline fallback as a proposal, without
an active install button or download. See
[installation readiness](../docs/developer/INSTALLATION-READINESS.md).
Do not publish unit-specific bench helpers, keys, identity partitions or NVS.
Do not substitute Contact Trigger images or generic Arduino board settings.
