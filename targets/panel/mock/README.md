# Offline interactive mock

Use the compact Vite production preview for assessment. From the repository root:

```powershell
npm ci --ignore-scripts
npm run build
npm run preview
```

Open `http://127.0.0.1:4173/`. Node 22.12 or later is required for the build tools. Vite is pinned and used only on the development computer; the generated browser assets have no framework, CDN or account dependency. Initial installation needs registry access unless cached.

`dist/web/` contains the minified host review build. The device SPA and optional touchscreen preview are built separately into `dist/device/`. `dist/embedded/` contains their gzip assets, license notices and response-header manifest, with a 128 KiB growth guard. Simulator and tab coordination are excluded from that package. Run `npm run check:assets` to verify current bytes and gzip integrity. Actual hardware partition fit remains unqualified. See [web asset build and storage](../docs/WEB-ASSETS.md).

The default page is the device web SPA. The interactive 480 x 480 panel preview is visible by default alongside configuration. Hide panel preview collapses it and remembers that explicit choice for the current tab. Open Simulator launches a separate tab for virtual controller creation, card/Aux/pixel-layout fixtures, monitoring faults and connection/update outcomes. Keep both tabs on the same hostname and port for local state sharing. See the [workspace guide](../docs/WEB-WORKSPACE.md) for creation, discovery, draft/save behaviour and conflict handling.

Use Vite for assessment. Direct-file opening is unsupported. Stop Vite with Ctrl+C.

The interaction examples below use configuration in the device SPA and fixture changes in Simulator. Example-device creation, fault controls, firmware test outcomes and engineering notes live only in Simulator; see [creation and release removal](../docs/MOCK-DEVICE-CREATION.md). The SPA retains a short preview notice. Load example venue deliberately loads sample configuration. The optional panel Color page has wheel/sliders/presets without hex entry; web Output controls retains hex entry.

The touchscreen uses fixed control pages. Devices appears only for multiple saved controllers. Single-controller selection is automatic; groups are saved target presets configured in the web UI. More > Admin settings also supports local cue setup. Cue/media/controller lists and the admin language list may scroll; results, monitoring and long confirmations use paging. Discovery and most setup remain in the web interface. More > Admin settings and More > Network settings use the shared web/local admin code. See [venue operation](../docs/VENUE-OPERATION.md).

A fresh profile shows the panel address and web setup instructions until a PixLite is saved. Use web PixLites to add one, or Simulator > Load example venue to load the example venue. Backup > Factory reset returns to empty setup after confirmation. Existing saved profiles are preserved. See [first use](../docs/FIRST-USE.md).

## Try the workflows

- Tap Welcome or Evening on the panel. Results progress through Sending, Accepted and simulated Verified states.
- Select a command outcome in Simulator, then try a group cue. An offline member blocks preflight; a member failing during dispatch gives a partial result. A lost response stays Unknown and is not retried.
- Edit a cue label, icon, target, media mapping or page order in Panel pages. **Draft preview** shows edits with output controls disabled. **Save changes** updates the saved simulation without triggering a cue.
- Open Protected actions to enable editable confirmation messages per command or per scene/playlist file, or protect an individual cue in Panel pages. Requests expire after 30 seconds and recheck their captured targets before dispatch. Group Blank always requires confirmation. See [protected actions and palettes](../docs/PROTECTED-ACTIONS-AND-PALETTES.md).
- In Display, upload a JSON colour palette, preview the draft and Save. The theme accent and cue swatches change without operating lighting. Restore Advatek orange stages the default palette; Reset demo restores orange with the fixtures.
- Open Visibility to show or hide command types, individual cue buttons, and scene/playlist files per controller. Checked means visible. Hidden items remain in configuration for restoration. Draft preview shows the result; Save applies it without changing playback. Visibility persists in backups and browser storage. See the [visibility guide](../docs/VISIBILITY.md).
- Open Controls on the panel. Play lets you select a scene or playlist and choose Play once or Loop. Groups show only filenames available on every selected device; configured cues can map different files per member. Selecting media alone does not play it.
- In Simulator, set a controller's microSD to Not inserted. The scene/playlist selectors and Play button grey out on the panel and web, with an explicit error naming the affected device. Any missing or unknown card status blocks media for the entire group, including cached cues. Reinserting a card restores selection without automatically playing. Colour, Live and intensity remain available.
- Open the optional Colour page for a wheel, presets and channel sliders. RGBW adds White; RGBWX can use explicit RGBCCT warm/cool mapping in PixLites. Mixed layouts are blocked. Display can hide this panel page; Visibility controls Set colour globally. Web Output controls has matching sliders. See [Colour page](../docs/COLOUR-PAGE.md). Play, Intensity and Live remain under Controls. Colour changes use an explicit Apply. Manual intensity controls work in Live and playback modes. Returning to Live preserves intensity overrides.
- Aux intensity appears only when Aux 1 is configured as an output on every selected target. In Simulator, use Aux 1 configuration to test Output, Input or Disabled. This is runtime fixture state only. The initial Facade fixture has an output, Garden has an input and adopted Studio has Aux disabled. For a mixed group, select a device or change the simulated configuration explicitly.
- Open Output controls on the web interface for media selection, output intensity, colour/Live actions, RGB sliders and per-member mode readback. Choosing a colour alone sends no simulated action. Draft preview disables these controls on both surfaces. The API calls manual intensity programmed intensity; DMX-channel-driven live intensity is not transmitted by this mock.
- Enable Power & fuses in web Panel pages, then open Devices > Facade > Power & fuses on the panel. The A4-S fixture shows bank voltage, per-port current and electronic fuse state. Watts are calculated only when output voltage and current are available. Simulate a trip, missing bank power, stale data or missing telemetry. The E16-S fixture has no powered-output monitoring. Adopt the A16-S demo to inspect physical fuse faults and the profile without output voltage measurements.
- In Simulator, Disconnect suppresses brief status changes for three seconds, then shows Reconnecting and transitions to Offline at 15 seconds from first loss. Two stable seconds restore Online, retaining setup throughout. Expand Controller media files in Simulator to remove or restore fixture files. A confirmed deletion hides broken operator cues and file options, retaining mappings in the editor. Offline changes reconcile on reconnect without replay. See [connection and media](../docs/CONNECTION-AND-MEDIA.md).
- Create example controllers in Simulator. Use PixLites in the SPA to find them, adopt them into the draft and rename them. Availability fixtures stay in Simulator. Groups edits require valid media mappings before saving.
- Edit Network, including Ethernet DHCP/static IPv4 and hostname (both radios disabled). Apply opens a 120-second confirmation window. Keep the candidate or use simulated failure to roll back. The browser stays connected throughout.
- Use More to test dim/wake and touch lock. Wake does not execute a cue.
- In Simulator, use Restart preview to replay the branded readiness gate and subtle progress bar. Local resources prepare behind the splash; controls remain inactive until handover. Offline controllers do not hold up local startup. See [startup timing limits](../docs/STARTUP.md).
- In Display, upload splash/wake artwork, customize the single wake prompt. Touch anywhere to wake; text contrast and the official logo variant adapt to the artwork. Set an optional passcode and an independent auto-lock timer. Passcodes are excluded from backups; imported protected settings require re-enrolment. This is a local touchscreen lock, not web authentication. See [Display and lock](../docs/DISPLAY-AND-LOCK.md).
- Open Firmware update to select a .bin file and start the preview update. Set failure outcomes and complete health confirmation or rollback in Simulator. The file fingerprint and technical limits are in Simulator > Preview details. No compatibility validation or flashing occurs. [Firmware update requirements](../docs/FIRMWARE-UPDATES.md).
- Export a redacted mock backup or import it into a draft. Network settings still need a separate Apply operation.

The unscaled panel coordinate system is exactly 480 × 480 CSS pixels. On small screens it scales proportionally. This is a browser approximation, not LVGL, an emulator of the board, or proof of touch performance.

## Offline boundary

There is no ADAR responder/client, HTTP device client, WebSocket, socket, discovery scan, controller write or hardware access. All device addresses are fixture data in the documentation address range. Content Security Policy sets `connect-src 'none'`. The only HTTP requests are static assets from the selected loopback preview server. General Save, network Apply, import, theme changes and draft preview produce no simulated output action.

Saved configuration and confirmed networking persist in this browser's local storage when available. Simulated playback/results reset on reload. Custom passcodes are retained only as separate salted admin and touchscreen verifiers. The initial provisioning code remains locally until changed so the unlocked panel can show it. All credential material is excluded from backups. Reset demo restores fixtures in this browser only. Do not enter actual credentials.

The current prototype uses system font fallbacks and the documented Advatek palette. Licensed brand fonts are not bundled. Two official Advatek logo derivatives are included under their [separate brand notice](../docs/assets/advatek/NOTICE.txt), with [provenance](assets/README.md). The twelve bundled PrimeIcons are from pinned 7.0.0 source; [PrimeTek's MIT notice](../docs/assets/primeicons/LICENSE) applies. `icons.ts` embeds the same shapes with internal IDs, redundant groups and metadata removed; path geometry is unchanged. No PrimeVue runtime is needed.

Networking defaults to automatic DHCP with AutoIP fallback. Open More > Network settings and enter a newly generated shared admin code to set a static IP/subnet using the keypad; optional gateway/DNS are available. The web Network page shares this code and can change it. Existing custom codes are preserved. The shared admin session expires after five minutes of inactivity or on reload. Unconfirmed changes roll back on logout or expiry. See [network access](../docs/NETWORK.md).

## Checks

The latest mobile and translation follow-up checks 844 messages per locale and
adds a reusable responsive browser runner. See the [responsive validation
record](../docs/RESPONSIVE-VALIDATION-2026-10-24.md) for browser versions,
portrait/landscape coverage, final results, reproduction and evidence limits.

```powershell
npm test
npm run build
npm run check:assets
```

The earlier AV terminology checkpoint recorded 65 Node tests and 349 targeted browser checks across 11 evaluator files, with 837 messages per locale. The preceding full-workspace checkpoint recorded 635 browser checks. See [historical validation](../docs/LOCALIZATION-VALIDATION-2026-10-24.md). Run browser evaluators only in a disposable context. Most start on `/simulator.html`; workspace and narrow scene layout tests start on `/index.html`, while the embedded suite runs against `dist/device` on a separate port. Some suites deliberately reset that context.

| Suite under tests/ | Checks |
| --- | ---: |
| mock-browser-evaluate.js | 89 |
| mock-boot-evaluate.js | 15 |
| mock-setup-evaluate.js and reload | 20 |
| mock-display-evaluate.js and reload | 28 |
| mock-firmware-evaluate.js | 15 |
| mock-admin-evaluate.js and reload | 28 |
| mock-admin-cues-evaluate.js | 27 |
| mock-availability-evaluate.js | 24 |
| mock-connection-stability-evaluate.js | 12 |
| mock-protection-palette-evaluate.js and reload | 36 |
| mock-media-protection-evaluate.js and reload | 26 |
| mock-colour-page-evaluate.js | 30 |
| mock-venue-operation-evaluate.js | 34 |
| mock-panel-network-evaluate.js and reload | 31 |
| mock-network-validation-evaluate.js | 28 |
| mock-power-bars-evaluate.js | 24 |
| mock-workspace-evaluate.js | 35 |
| mock-applicability-evaluate.js | 18 |
| mock-embedded-spa-evaluate.js | 31 |
| mock-audit-evaluate.js | 15 |
| mock-scene-list-evaluate.js | 17 |
| mock-scene-layout-evaluate.js at 390 pixels | 7 |

Reload suites must run immediately after their matching suite. The [validation record](../docs/OFFLINE-MOCK.md) lists evidence limits.

Monitoring profiles are illustrative immutable fixtures, not assertions about every A-Series controller or firmware. Live integration must query capabilities, handle null statistics and identify stale samples. Monitoring does not reset fuses or change protection limits. See the [control and monitoring contract](../docs/COLOUR-AND-MONITORING.md).

The web SPA now requires the same admin passcode as local Admin settings. After factory reset, read the generated code on the unlocked Simulator panel. Scenes/playlists use extension-free lists. Configure scene or colour cues from More > Admin settings or web Panel pages. See [shared access and cue setup](../docs/ADMIN-AND-CUES.md).

Protected actions and command Visibility now disable irrelevant options with brief reasons. Saved values are retained. RGB-only controllers also grey out W/X role assignment. The confirmation-message field becomes editable when Require confirmation is enabled.

Individual scenes and playlists support controller-specific confirmation messages under Protected actions. Rules apply through direct playback and mapped cues, including groups. They do not inspect playlist transitions or external commands. See [protected actions](../docs/PROTECTED-ACTIONS-AND-PALETTES.md).

The current interface adds shared offline English (US), French Beta and Spanish Beta, with header and local admin language selection. See [localization](../docs/LOCALIZATION.md). The redundant SPA power view is replaced by read-only controller statistics and confirmed simulated restart under [Diagnostics](../docs/DIAGNOSTICS.md).
