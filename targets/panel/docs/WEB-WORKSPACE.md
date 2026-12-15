# Device web workspace and Simulator

25 October 2026. Both surfaces are offline browser prototypes. Neither communicates with hardware, configures a host network interface or installs firmware.

Scope clarification, 12 November 2026: the prototype behavior described below is broader than the separately installed panel workspace. The installed workspace can save controllers, cue pages and bindings, cue icons/accents, brightness, home and wake settings. It also has separate authenticated lock, network and signed-update operations. Controller groups, global visibility/confirmation policies, custom palettes and splash/wake artwork are not implemented in its saved profile. Release 59 replaces those unsupported editors with guidance. The native and controller hardware gates remain separate; see the [current UI review](developer/REVIEW-FULL-UI-2026-11-12.md).

## Device interface

Build with `npm run build` and serve with `npm run preview`. Open `http://127.0.0.1:4173/` for the device-facing SPA. Its hash routes work without server route rewriting.

Sign in with the same administrator code as the local panel. Fresh/reset codes appear only on the unlocked physical-panel mock. See [shared admin access and cue setup](ADMIN-AND-CUES.md).

The sidebar follows setup and operation order: Overview, PixLites, Groups, Panel pages, Display, Visibility, Output controls, Protected actions, Network, Backup, Firmware update and Diagnostics. Adopt controllers before making groups and cues, then configure presentation and operator controls. Protected actions sits above Network, with occasional maintenance at the bottom. Overview reports saved controllers, connection state, pages and cues, with links into setup. The panel address appears during first-use setup and in Network or the explicit Configure in browser view. After commissioning, it is omitted from Overview and normal touchscreen pages, and from the shared web header except on Network. Losing a controller connection does not make the panel uncommissioned. Controller addresses remain available where needed to identify playback targets.

Use the global Save changes and Discard controls for configuration drafts. Saving does not operate outputs. Networking uses the shared admin session, with a separate Apply, confirmation deadline and rollback. Firmware selection remains a simulation; complete its test restart in Simulator.

In the signed-in installed workspace, **Backup > Export configuration** downloads the last confirmed panel settings. The file includes cue pages, saved controllers, playback bindings, brightness and wake settings. It excludes administrator and operator credentials, network settings, firmware state and controller output state. **Import to draft** validates that file and uses the current panel revision for the draft. Review it before selecting **Save changes**, or discard it. Existing unsaved edits must be resolved before importing. The Simulator uses a separate backup format.

Panel pages supports adding/removing pages and cues, labels, icons, commands, media bindings, targets and confirmation wording. Groups supports named controller selections. Controller removal is blocked until its group memberships and cue references have been removed or reassigned. Controller discovery and manual IP adoption stay in the web interface.

The interactive 480 x 480 panel preview is shown by default beside the editor on wide screens and below it on narrow screens. Show panel preview restores it after it has been hidden. Hide panel preview recovers editor space. Saved panel and Draft preview remain distinct. Draft preview disables output controls. An explicit Hide choice is remembered for the current tab, including reloads. A fresh session shows the preview; it also stays available if browser session storage is blocked. Preview visibility is a per-tab session preference, not device configuration. The preview is included in the measured embedded package.

The SPA uses brief task instructions and one preview notice. PixLites contains discovery and adoption, without example-device creation or fixture controls. See [mock creation and removal](MOCK-DEVICE-CREATION.md).

The installed workspace previews Cues, More, and Browse scenes. Browse scenes uses the most recent catalogue already verified in PixLites for the selected saved controller. It shows visible files and supports local page, tab, file and repeat selection. Refresh and Play are disabled in the preview. Configure in browser uses the current HTTPS origin and directs operators to the physical panel for setup codes and local Admin settings. Saved and draft previews can show their wake prompt and brightness independently. The preview simulates dimming after one minute on the screensaver and turning off after five minutes while the browser session remains active. Click or tap the dark preview to wake it. The separate Simulator remains the reference for workflows still being brought to the firmware.

The preview also shows Devices when the selected saved or draft roster has at least two controllers. It lists five controllers per page and opens Browse scenes with the selected controller. Back returns to the same roster page. Navigation uses local preview data and sends no controller requests.

In the installed workspace, use **Connect by IP** when discovery gets no reply. Enter the controller's IPv4 address and Ethernet MAC from its label or setup screen. The entry stays in the draft until Save and appears as a generic PixLite Mk3. Use **Verify controller** after saving to check the address and MAC over HTTPS before issuing output commands.

To create a tile, verify a saved controller in **PixLites**, then open **Panel pages** and choose **Add playback cue**. Enter a label and select the controller, a visible scene or playlist, and a repeat setting. You can also bind an existing tile. Save stores the binding without changing controller output. A fresh catalogue read is required to select a new file after reload. On a playback-enabled panel, tap the bound tile and review the controller, file and repeat setting before confirming on the touchscreen. The browser preview cannot run the bound cue.

## Separate Simulator tab

Open Simulator from the header. Keep it on the same origin, including hostname and port. Create virtual controllers here, then find or connect to them from PixLites in the device interface. Creation does not adopt a controller or save the panel profile.

The three fixed mock profiles are A4-S Mk3, E16-S Mk3 and A16-S Mk3, with one virtual instance per profile. Names and IP addresses are editable at creation; model capabilities are immutable. Addresses must pass IPv4 host validation and cannot duplicate another virtual controller. These limits describe the test fixtures, not planned device capacity.

Simulator owns disconnect/reconnect, card insertion, confirmed media file deletion, Aux direction, pixel layout, monitoring faults, DHCP/AutoIP availability, command outcomes, startup/splash/idle tests and updater outcomes. Load example venue deliberately restores sample configuration. Factory reset virtual panel clears the panel profile and credentials while leaving the external virtual controllers available for discovery.

The optional preview inside the SPA and the Simulator preview use the same renderer. They are alternative views of local mock state, not two physical panels.

Simulator also contains the firmware health/rollback test controls, selected-file fingerprint, engineering activity log and a collapsed Preview details section. That section describes authentication, connection timing, fixed capability profiles and unqualified firmware checks. Operational help, unavailable-feature explanations and required confirmations remain in the SPA.

## Local coordination and conflicts

The host review build uses BroadcastChannel for settings drafts and simulated runtime state. Uploaded artwork, firmware metadata and a bounded activity log may cross between local preview tabs; firmware bytes, passcode verifiers and administrator sessions are not broadcast. Saved settings persist in browser storage. Storage events refresh local credential records without granting administrator authorization.

The Simulator can preview a web configuration draft without committing it. An external saved-profile change does not overwrite an unsaved web draft. A banner opens an explicit reload confirmation, with Cancel preserving the draft. Save, import, reset, discovery and reconnection never replay an output action.

Keep one device editor and one Simulator open for assessment. The bridge is not a distributed controller or authenticated transport. If a tab disappears while a mirrored operation is pending, the peer expires after 16 seconds and the mirrored result becomes Unknown without retry. Committed output state is not reconstructed from a response that was never received. Runtime conditions are temporary and reset on reload.

Simulator owns fixture identities. It ignores an editor runtime snapshot whose virtual-controller set or metadata differs from its current fixtures. This prevents a delayed startup snapshot from undoing a just-created or removed example controller. It is a local preview consistency guard, not general multi-client conflict resolution.

## Device packaging

The host build is `dist/web`. The separate embedded build is `dist/device`, then gzip-packaged in `dist/embedded`. Simulator code and cross-tab coordination are removed at build time; the SPA and optional preview stay. All ten device assets, including language catalogs, licenses and logos, are covered by hash and gzip round-trip verification.

The 384 KiB raw and 128 KiB embedded growth guards remain in force. Passing them establishes an asset-size budget only. Board flash partitions, firmware, heap, native panel rendering, server authentication and live API integration still require qualification. See [web assets](WEB-ASSETS.md).

Because the embedded preview has no Simulator, a successful simulated update completes after its restart step without a separate health-choice prompt. This releases the preview lock only. It does not install or validate firmware. Production update health checks and rollback remain required by [firmware update requirements](FIRMWARE-UPDATES.md).

## Browser checks

The optional Panel preview keeps its final layout space from the initial HTML,
but remains hidden, inert and excluded from accessibility until document load
and local startup have finished. It appears about two seconds later with a short
opacity fade. Later preview restarts do not repeat this host-page reveal.
Web page changes have a short content entry fade; cue swipes and local menu
transitions keep their existing directional motion. Reduced motion removes the
animations. This is browser presentation, not measured native-panel timing.
The 28 October reveal changes and their new normal/reduced desktop/mobile
regressions remain source only until current-source review and execution pass.

Device assets shorten presentation class/ID tokens consistently across HTML, CSS and JavaScript. Selected private JavaScript helper identifiers are also shortened consistently. Persistent configuration keys, data attributes and raw protocol filenames retain their original values. The host review build retains readable presentation identifiers.

Run browser evaluators only in a disposable loopback context. Existing panel interaction suites use `/simulator.html`, whose hidden editor supports the legacy configuration assertions. This does not replace real SPA user-flow coverage. `tests/mock-workspace-evaluate.js` starts on `/index.html` with a disposable initial-code profile and signs in, opens and closes its own same-origin Simulator window, and checks routing, preview, creation/discovery, draft/save synchronization, commands, monitoring and external-change handling. It stores `window.WorkspaceTestResult` even if the popup closes. Treat any returned `error` as failure.

Use `npm run test:browser` for the complete evaluator suite and reload companions. Start the host and embedded Vite previews first. The runner uses separately installed Playwright browsers, creates a new context for each evaluator family, enforces loopback URLs and checks runtime errors and unexpected external requests. See [Contributing](../CONTRIBUTING.md) for optional environment settings.

The actual embedded build is separately checked without the host snapshot API: all 12 routes render, the optional panel preview opens, Simulator links are absent and runtime resources stay local. Responsive checks must cover both preview states and the separate Simulator.

`tests/mock-spa-preview-evaluate.js` starts on the device SPA in a disposable context. It checks all routes for misplaced fixtures and engineering notes, rejects device-side fixture mutations, creates and adopts an example through Simulator, and verifies update outcomes, activity mirroring, output preservation and all three languages.

The current interface adds shared offline English (US), French Beta and Spanish Beta, with header and local admin language selection. See [localization](LOCALIZATION.md). The redundant SPA power view is replaced by read-only controller statistics and confirmed simulated restart under [Diagnostics](DIAGNOSTICS.md).

Saving retains the current editor route and scroll position. Busy state disables the current form without rebuilding it; the result then updates the view. Catalogue loading reserves the same control space, and identical preview markup retains its existing elements and animations. See [save stability validation](developer/VALIDATION-SAVE-STABILITY-2026-11-12.md). These are browser checks, not physical LCD verification.

## Custom logo candidate, 14 November 2026

Display accepts static PNG or WebP files up to 240 by 64 pixels and 32 KiB.
The browser validates the container and dimensions before decoding, then converts
pixels to a shared RGB565/alpha record capped at 16 KiB. Animated images,
unsupported formats and excessive converted complexity are rejected. No external
image URL, metadata or executable artwork is retained.

Save logo is independent of Save changes. Its public read endpoint provides only
that logo for unauthenticated sign-in; updates require the current web credential,
active numeric same-origin checks, profile revision and logo revision. The native
Cues header and installed preview share its aspect-preserving 144 by 29 pixel slot.
The workspace header, setup, startup, wake and other pages retain Advatek branding.
Restore Advatek logo needs Save logo. Configuration exports exclude this separate
asset; factory reset clears it. Physical acceptance remains pending.

## Global accent candidate, 14 November 2026

Web Display now offers a direct Global interface accent picker. Draft preview
changes both previews without writing. Save changes commits the single hex
colour in profile schema 14, with backup/import, revision and recovery-firmware
checks. The native Admin form offers Orange, Blue, Teal, Violet and Silver,
retaining any custom colour selected on the web. Theme-following cues, active
navigation, primary buttons, selected tracks and controls use the saved accent;
fixed cue colours, logos, status meanings and lighting values remain unchanged.
A bounded public GET supplies only the saved hex colour to web sign-in. Older
profiles migrate to orange without a storage write. Custom accents cannot be
saved while the recovery image cannot read schema 14. Physical acceptance is
pending; this candidate has not been installed.
