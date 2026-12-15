# Venue operator touchscreen

23 October 2026. Offline mock behaviour only. The touchscreen operates configured controllers; the browser handles discovery, adoption, groups, mappings, layouts and most setup. Passcode-gated local cue setup and networking are the explicit exceptions.

## Navigation and targets

- Cues opens the configured cue pages.
- Devices appears only when more than one controller is configured. It lists saved controllers, never discovery candidates or group entities. Device detail offers playback, intensity, colour, Live and supported read-only monitoring.
- Controls offers Play, Intensity and Live on fixed screens. Colour has its own optional page rather than a second nested tab.
- More separates Sleep screen and the optional configured Lock screen from passcode-protected Admin settings. The Configure in browser card shows the address and opens initial-code guidance. Network is inside Admin settings on configured panels. First-use setup keeps its direct gated Network entry. Power & fuses and Last action appear only when relevant.

One configured controller is selected automatically, with its name shown instead of a target chooser. With multiple controllers, target menus distinguish **Controllers** from **Saved selections**. Groups are named target presets configured in the web interface. Selecting a preset sends nothing. Only the following explicit Play, Apply, Set, Release or Live action operates its members. No separate group dashboard or group setup screen is exposed on the touchscreen.

The Devices count uses saved controllers, including disconnected ones. It does not shrink when a network response is lost. This preserves the existing reconnect debounce, offline visibility and recovery behaviour. With a single configured controller the Devices menu stays hidden during an outage; output commands still block immediately.

## Scrolling and paging

Touchscreen control pages do not scroll. Intensity fits its three mode tabs, target/output selection, requested percentage/readback, slider and two actions within the fixed body. Play uses fixed selection and action rows; media menus may scroll their scene/playlist lists. Live summarizes the selected controllers' modes instead of stacking an unbounded member list. Detailed explanations and setup fields remain in the web UI.

Scrolling is reserved for lists of cues, media or configured controllers. The current cue grid uses explicit page navigation. Results show one member per page. Monitoring shows all ports together for devices with up to four ports, without Previous/Next controls; larger controllers retain three ports per page so their readings stay legible. Long protected text or storage errors use Previous/Next controls. All content is retained across those pages; paging sends no command. Confirmation paging retains the original single-use request and 30-second deadline.

Power monitoring remains read-only. The panel shows aggregate current/power, bank/fault status and per-port states. Each port's current has a bar on an explicitly labelled 0 to 7 A scale beside its numeric reading. This is a display scale, not a fuse rating, trip threshold or protection setting. Above-scale readings keep their actual number and accessible description while the bar stops at full scale and gains an outline. Missing current uses an unavailable label and patterned track without a meter; confirmed zero uses an empty meter. Fault labels and severity remain visible, and stale, absent or disconnected telemetry hides the readings and bars. Aggregate current has no 7 A bar because it is the sum of multiple outputs. The web Panel pages setting controls whether this touchscreen page is shown. Read-only network and device statistics are available under Diagnostics.

The bars are 144 x 10 logical pixels. Load colour follows measured current, independently of fuse status: green below 4.9 A, amber from 4.9 A up to 6.3 A, and red at 6.3 A or higher. These boundaries are 70% and 90% of the requested 7 A display scale, chosen for visual guidance rather than hardware protection. Accessible value text includes the load band as well as the actual current. Missing and stale measurements do not acquire a load colour.

Current, power and bank voltage use the same numeric text size. When all raw bank readings are known and equal, one Bank voltage box shows the common value, including a valid shared zero. When readings differ or any bank is unknown, B1 and B2 have separate labelled boxes. Equality is checked before rounding, so different raw voltages never collapse merely because their displayed text matches. The panel keeps the boxes in one fixed row; the web interface uses a two-column grid when separate bank boxes are needed. Unknown values use a smaller Unavailable status label rather than a fabricated number. Bank voltage is the input-bank measurement, not a substitute for pixel output voltage in the watt calculation. The existing output-voltage capability requirement for calculated watts remains unchanged.

Monitoring is gated by supported power-management capabilities. Only the powered A-Series demo profiles expose monitoring actions; the E-Series and unknown profiles cannot supply readings or force the device monitoring action. Editable model names and imported labels do not grant capabilities. Firmware must validate the actual A-Series identity and reported `constant:dev.pwrOut`/`pwrPixVolts` capabilities rather than infer support from its display name. These capability flags and `statistic:dev.bankVolt` millivolt readings are documented in Advatek Lighting's PixLite Mk3 API v1.9, V20260617, sections 7.2.1 and 7.13.1; see the shared versioned references. No live capability query is implemented in the offline mock.

On the native panel, Browse scenes verifies the selected controller's capabilities during its read. Open Output controls and choose Power & fuses if the controller supports it and the page is enabled in shared Panel pages settings. Refresh repeats identity verification and requests one read-only sample over the same wired HTTPS connection. Current, bank voltage and fuse state come from that sample. Wattage is available when every output reports valid current and measured output voltage. The panel removes readings immediately when its Ethernet link drops and expires each sample after 15 seconds. Paging does not contact the controller. The installed preview uses the selected controller's most recent verification sample and the saved or draft visibility preference. Preview readings expire 15 seconds from the start of that verification request. Verify again in PixLites for another sample. Physical A-Series measurements remain pending.

The voltage-box revision passes 21 monitoring checks, 34 venue-operation checks and 89 main interaction checks (144 browser checks). The monitoring suite covers differing and missing bank voltages on both surfaces, supported A-Series readings, absent E-Series widgets and rejection of an unsupported monitoring action.

The equal-voltage sizing revision passes 24 monitoring and 34 venue-operation checks (58 browser checks), including equal zero readings, differing raw values with identical rounded text, missing banks, matching numeric font sizes and summary-box bounds.

The 24 October 2026 wider-bar revision passes 16 [load-bar checks](../tests/mock-power-bars-evaluate.js) and 34 venue-operation checks. These cover all four A4 ports on one fixed screen, meter dimensions and colour boundaries, zero/full/above-scale/unknown readings, faults, stale/absent telemetry, all sixteen A16 ports through paging and no output action from monitoring. The 89 main browser checks passed for the initial load-bar revision. Values used for edge checks are injected offline fixtures.

![Fixed touchscreen Controls page](assets/mock-venue-controls.png)

## Evidence

The [venue-operation browser suite](../tests/mock-venue-operation-evaluate.js) adds 34 checks to the previous 259, for 293. Checks cover fixed layouts and touch targets, media errors, setup separation, saved-only Devices, single-controller imports and disconnects, group commands, all sixteen monitoring ports, long multiline confirmation text, member-result paging and output invariants. The local networking addition brings the model suite to 39 tests and the browser total to 324. See [network configuration](NETWORK.md). The suite also passes at a 390-pixel browser width, including long controller names and paged storage errors. Browser results are not physical display or device evidence.

## Subtle state transitions

New inline warnings and blocking panel prompts fade in over 200 ms. Existing warning text does not replay the fade on unrelated rerenders or keypad entry. Blocking prompts dim underlying controls to 82% brightness over 220 ms; cancellation restores brightness over the same interval. Inline media warnings slightly darken the panel background and supporting controls while the warning stays legible. Web dialogs use a lighter backdrop with a short fade. These transitions change no layout, hit area, confirmation expiry or command eligibility. Underlying controls become inert immediately for blocking prompts. Reduced-motion mode applies the final states without these animations.

The 12 connection-stability, 24 availability, 31 protection/palette and five protection reload checks pass after this change. Direct browser observation also verified warning entry, unchanged-warning stability, dim/restore behaviour, no output on cancellation and immediate reduced-motion states. These are offline browser checks, not physical display performance measurements.

## Task-first offline navigation

The offline panel adds Browse scenes and Areas & groups above the six bound
favourites. The scene library uses the current controller/group selection and
existing scene/playlist visibility, storage and confirmation rules. Selecting a
file stages it; Play is still explicit. Hidden media commands cannot be exposed
through this shortcut.

Areas & groups lists saved groups and individual controllers only. Choosing one
changes selection, not lighting. Its overview links to media and intensity;
opening the picker from an adjustment page returns directly to that page. A
favourite carries its bound target into subsequent adjustments. Group members
retain independent action results, and release removes the intensity override
without issuing a playback-mode command.

The first wake touch remains consumed. Fixed screens remain non-scrolling;
controller/group and media lists may scroll. Back controls are visible and no
long-press or standby-output gesture is introduced. This is browser-only
interaction work, not native-panel or physical lighting qualification. See the
[interaction reference](developer/RITHUM-INTERACTION-REVIEW.md).

Cue pages use left/right swipes, edge arrows and small page dots. Navigation
changes the displayed page only. Dragging across a cue does not run it. A
brief action message appears near the top of the screen; member results remain
available under More after that message clears. A single cue page hides the
arrows and dots.

The direct scene browser keeps one target picker and an anchored Play button.
Scenes and Playlists use lightweight tabs; Repeat opens a secondary choice.
Selecting a row or changing Repeat does not start playback. Scene names wrap
inside the scrolling list, and routine instructional text is omitted. Storage
errors remain explicit and paged when needed.

Intensity uses one controller/group dropdown and a separately labelled output
choice. The extra controller shortcut beside the dropdown is removed. Mode
tabs use a light underline. When the staged and current levels match, only
the priority is shown beneath the large value. Different levels and mixed
group states keep explicit readback information. Dragging still previews only;
Apply and Release retain their existing intensity-only behavior.

On the native panel, open Browse scenes, select one saved controller, then open
Output controls > Intensity. Refresh reads the available outputs and their
live and programmed factors. The slider stages a percentage. Apply and
Release name the controller and output and require a second touch to confirm.
After a command, Refresh is required before another change. Native group
intensity and physical controller verification remain open. Installed Output
controls and the saved display preview now provide an explicit Read intensity
action with the controller's Operator credential. It reads the current supported
outputs, live factors and programmed factors without arming a native credential
or changing output. Selecting an output or moving the slider sends nothing.
Apply captures the output and percentage for confirmation; Release captures
only the output. Both require fresh identity and output checks before one
intensity request, then exact programmed-priority readback with other programmed
outputs preserved. They do not issue a playback-mode command. Every completed Apply or Release attempt
discards the old reading and requires another explicit read before applying
again. Draft preview disables these actions. A late or uncertain result remains
unknown and is never retried automatically. This is candidate source and host
fixture evidence; current hardware verification remains pending.

More > Sleep screen uses a moon icon and opens the configured touch-to-wake
screen. It does not change lighting or claim to power down the display. The
first wake touch is consumed. The Simulator calls its equivalent preview
control Show wake screen.

The configured More screen exposes Sleep screen, and Lock screen only after
a touchscreen passcode is configured. Configure in browser combines the numeric
address with the existing initial-code guidance. Network, language and cue
setup are grouped under the shared-code Admin settings entry. First-use setup
retains its direct gated Network entry. Last action and single-controller
Power & fuses are secondary entries that appear only when relevant.

## Tap and swipe isolation

Cue selection is committed after a completed tap. An undecided contact does not use the orange cue-selection pressed outline. Once movement exceeds the tap tolerance, returning to the start point does not restore tap eligibility. A final release position is checked even when intermediate movement samples were absent. Short, vertical, diagonal, cancelled and slow drags do not become cue actions.

Browser drag cancellation remains latched until a new primary contact begins, including delayed compatibility clicks and loss of pointer capture. Secondary contacts cannot clear it. Keyboard activation remains available. Thresholds use the panel's logical 480-pixel coordinates so scaled previews follow the same policy. Native LVGL applies the release-position check and keeps cue pressed styling neutral until a tap completes. See [swipe isolation validation](developer/VALIDATION-SWIPE-TAP-2026-11-12.md).
