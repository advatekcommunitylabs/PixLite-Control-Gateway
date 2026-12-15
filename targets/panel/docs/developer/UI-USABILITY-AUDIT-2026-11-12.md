# UI design and usability audit, 12 November 2026

This review covers the current browser workspace and simulated touchscreen. It does not qualify the physical LCD, native LVGL screens, controller outputs or firmware installation. The last verified hardware release is 70; this pass installs nothing. The coordinator remains stopped, and the A4-S/E16-S gates still prevent publication.

## Method and standards

Used browser control on isolated empty and configured panel fixtures. Reviewed all twelve workspace sections, light and dark themes, desktop and narrow layouts, sign-in, saved/draft presentation, navigation, preview More and Admin, and sign-out. Browser assets and API responses were local. No real panel or controller connections were made.

The baseline is [WCAG 2.2, W3C Recommendation, 12 December 2024](https://www.w3.org/TR/2024/REC-WCAG22-20241212/), published by the W3C Accessibility Guidelines Working Group. Relevant guidance includes [focus order](https://www.w3.org/WAI/WCAG22/Understanding/focus-order.html), [bypassing repeated content](https://www.w3.org/WAI/WCAG22/Understanding/bypass-blocks.html), [non-text contrast](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html), reflow, visible focus, names and labels, and target size. These checks are not a WCAG conformance certification. Screen-reader use, arbitrary user content and the complete hardware workflow require further assessment.

The design review also used [Jakob Nielsen's usability heuristics](https://www.nngroup.com/articles/ten-usability-heuristics/), published 24 April 1994 and last reviewed 30 January 2024. These are design guidance, not a normative standard. Saved/draft feedback and explicit confirmation support understandable state and error prevention. The theme icon and persistent Sign out reduce the need to remember where an action is hidden. The Advatek palette, existing page structure and familiar controls remain consistent rather than introducing a new visual system.

The static HIG audit was used to locate candidates for inspection. Its Apple-specific fonts, icons and system-color recommendations do not replace the project's Advatek branding and licensed PrimeIcons assets. Its empty-button warning was not accepted as a runtime defect: the theme button already had a localized accessible action name and received an icon at render time. The actual problem was the settings cog's meaning.

## Findings and changes

| Priority | Finding | Implemented improvement | Verification |
| --- | --- | --- | --- |
| High | Rebuilding the editor removed the focused navigation button. Focus fell to the document body. | Focus moves to the new section heading; field restoration stays within the existing section. Selecting the current route also offers a stable content destination. | Real keyboard route activation in all three browser engines. |
| High | Repeated header and twelve-item navigation had no direct keyboard bypass. | A localized, focus-visible Skip to configuration control moves focus and scrolls to the editor without changing the hash route. It is hidden before sign-in. | Tab/Enter journey and a bypass from the bottom of a long page. |
| High | Input/select boundaries were faint in both themes. | Separate control-border tokens distinguish editable fields while retaining quiet card separators. Textareas use the same boundary token. | Computed border/background contrast on rendered enabled fields across routes and themes. |
| Medium | A settings cog performed a theme switch. | Pinned PrimeIcons moon/sun show the destination theme, retaining localized action names. | Browser interaction, SVG path binding and upstream asset provenance. |
| Medium | Sign out was only discoverable inside Network. | One visible authenticated header action is available from every workspace section. The Simulator retains its separate local Admin control. | Sign-out from Diagnostics, plus existing session invalidation cases. |
| Medium | Preview overlays allowed underlying text to show through. Opening a preview dialog also lost keyboard focus. | Opaque charcoal dialog surfaces, named dialog semantics, focus entry and return to the opener. The web editor remains usable beside the nonmodal preview. | Preview Admin keyboard open/close and computed solid background. |
| Medium | Horizontal mobile navigation could leave the active route outside the visible strip. | Center the selected route in the navigation strip after rendering or resizing. | Narrow-screen route journeys and screenshot inspection. |
| Maintenance | Navigation labels, heading labels and route allowlists could drift independently. | One typed, localized section registry supplies navigation, headings and route validation. Renderer coverage is checked by TypeScript. | Strict compilation, catalog checks and all route journeys. |

Field boundary contrast against the field surface changed from approximately 1.35:1 to 3.83:1 in light mode, and from approximately 1.54:1 to 4.23:1 in dark mode. Exact measurements and fixture results are retained privately. WCAG's 3:1 non-text criterion applies to necessary visual identification; it is not a requirement to darken every decorative divider.

Enter-to-sign-in already worked and was retained. Existing explicit Save, save-button order, separate network Apply, default preview visibility, delayed preview reveal, reduced-motion behavior, Ethernet-only policy and action-confirmation boundaries are preserved. User-defined labels, addresses and media names remain untranslated.

## Code and asset cleanup

- Added `mock/sections.ts` and included it in the localization scanner.
- Removed the duplicate route-title and route-allowlist definitions.
- Reused the existing focus outline for links, disclosure summaries and editor headings; removed the redundant textarea focus rule.
- Added the exact upstream `sun.svg` from the existing PrimeIcons commit, with Git blob and SHA-256 provenance and the existing MIT notice.
- Corrected the stale PrimeIcons README claim that firmware artwork conversion was still unimplemented. This pass changes browser assets only.
- Corrected an ordering assumption in the cross-tab workspace fixture. A profile-reset notice can arrive before credential revocation. The fixture now waits for the old session to be revoked before reauthentication; it retains the same bounded waits and assertions. Production credential and language guards are unchanged.

## Validation

The final complete offline run passed on the frozen source. The earlier broad pass preceded the last dialog/navigation changes and is retained as interim evidence only.

| Check | Final result |
| --- | --- |
| Strict TypeScript and localization | Passed; 1,265 messages have matching catalogs and placeholders. The new usability fixture was also checked separately under strict TypeScript. |
| Node tests | 96 passed. |
| Full browser fixtures | 150 result records across Chromium, Firefox and WebKit, with no errors. The corrected cross-tab flow passed 37 checks in each engine. |
| Responsive workspace | 4,752 layouts and 366 interaction checks, no failures. |
| Guide | 396 layouts and 24 interaction flows, no failures. Functional checks enforce CSP; the existing WebKit guide screenshot-only context bypasses CSP for capture-tool compatibility. |
| New installed UI usability fixture | 18 contexts, three engines, three languages, two widths and 432 light/dark section combinations. Keyboard sign-in, bypass, heading focus, field-border contrast, active navigation, resizing, dialog focus and sign-out passed. |
| Installed workspace protocol fixture | Setup, credentials, saved/draft editing, simulated controller operations, preview, update controls and backup restore passed. All endpoints were intercepted; this is not physical controller or update/recovery qualification. |
| Installed session boundaries | All 18 empty/configured contexts passed for sign-out, expiry and pagehide. Unsaved changes were discarded and no configuration writes occurred. |
| Installed asset package | 10 assets: 429,238 raw bytes, 124,350 gzip bytes and 127,636 stored bytes including the manifest. Existing 420 KiB raw and 128 KiB stored guards passed. |

The new usability fixture routes requests before navigation, supplies fake profile/observation responses and refuses unexpected traffic or writes. Its seven runtime files were byte-identical to the final packaged runtime. Source pins also matched after validation. The raw package has 842 bytes of remaining headroom within its current guard.

Reproduce the complete offline run with `npm run test:all`. For installed fixtures, first run `npx vite build --mode panel` and `node --experimental-strip-types tools/package-web-assets.mts --panel`, then run `node --experimental-strip-types` with each of `tests/check-installed-ui-usability.mts`, `tests/check-installed-discovery.mts` and `tests/check-installed-session-boundaries.mts`. These fixtures use intercepted requests and must not be pointed at hardware.

Private evidence is under `.local/ui-audit-20261112-053044/`, including the preserved baseline package, HIG reports, before/after screenshots, fixture logs and regression receipts. Failed fixture/test-helper attempts are retained separately from product failures.

The second broad run exposed a WebKit timeout while changing language after a remote reset. Three isolated diagnostic runs passed. A controlled 500 ms credential-event delay combined with a 1,000 ms Spanish-module delay reproduced the same timeout: language was requested while the old session was authorized, then credential revocation cancelled the pending request. That experiment demonstrates the fixture race, without reconstructing the exact event order of the original uninstrumented failure. The corrected fixture passed all 37 checks under the same delayed ordering, followed by the successful complete broad run. The failed report and compiled assets are preserved.

The owned browser tab, local audit fixture servers and disposable test previews were closed. No hardware state, shared coordinator state, firmware image or GitHub state was changed by this audit.

## Remaining boundaries

French and Spanish remain Beta. No claim is made for measured LCD color, physical touch accuracy, native animation smoothness, firmware recovery or live-controller behavior. Installed feature gaps in visibility, custom protection, group output controls, artwork and native localization remain listed in the parity audit. This presentation pass does not implement those backends or remove their release gates.

The saved/draft distinction and disabled Save footer remain deliberate. Mobile navigation still scrolls horizontally, with the active route brought into view; a different mobile information architecture would need a separate interaction design and testing pass.
