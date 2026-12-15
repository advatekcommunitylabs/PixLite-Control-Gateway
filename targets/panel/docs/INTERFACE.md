# 480 × 480 interface

Status: design specification. The [SVG concept](assets/panel-concept.svg) illustrates the primary cue page. It is not a running prototype.

The [offline browser mock](../mock/README.md) now implements an interactive approximation of these screens and the configuration workflow. It uses simulated state and does not run on the panel. See [mock validation](OFFLINE-MOCK.md).

## Panel operation

Use high-contrast text, Advatek orange `#F15A2C`, charcoal/neutral surfaces, the pinned PrimeIcons subset and large touch targets. Follow the [Brand Hub and Toolbox findings](BRAND-AND-ICONS.md). Colour always has a text or icon counterpart. Do not present an unknown or stale controller as ready. Use the public Community Labs identity; confirm original brand assets before including them.

| Region | Proposed geometry | Content |
| --- | --- | --- |
| Header | x16, y12, w448, h44 | Page title; reachable/saved device count; stale/partial warning |
| Cue grid | x16, y68, w448, h288 | 2 columns × 3 rows; tiles 218 × 88; 12 px column and row gaps |
| Context strip | x16, y368, w448, h40 | Selected device/group, current media or mixed state, last result |
| Navigation | y420, h60 | Cues, conditional Devices, Controls, optional Colour, More; equally divided with at least 48 px targets. Controls contains Play, Intensity and Live |

This layout leaves 12 px between major regions. Each cue tile reserves an icon area, a two-line label and a short state line. Test long labels, missing glyphs and clipping on the actual display. Default type sizes: 24 px headings, 20 px cue names, 16 px secondary state. These are design targets pending physical legibility tests.

### Screens

| Screen | User action | Required feedback |
| --- | --- | --- |
| Cues | Tap a named scene/playlist cue; use explicit previous/next-page buttons | Pressed feedback, then pending, accepted, verified or failure; page indicator |
| Devices | Select a saved controller, shown only for multiple configured controllers | Name, mode, media, connectivity and state age; scrollable large rows |
| Device detail | Inspect playback; choose Blank outputs or Return to Live | Explicit affected target; unavailable controls disabled with reason |
| Play | Select a scene or playlist and repeat option, then explicitly Play | Group selection lists shared filenames; selection alone sends no action |
| Intensity | Select target and Pixels/Aux (Aux must be an output on every target); drag a large slider; Release override | Requested percentage and readback shown separately; Mixed when group values differ |
| Colour | Choose target and colour using wheel, sliders or presets; explicitly Apply | Selection changes preview only; per-target outcome after Apply; disabled in draft preview |
| Live | Explicitly return selected targets to network input | Per-device mode readback; programmed intensity overrides remain unchanged |
| Power & fuses | Open a powered controller's detail and inspect monitoring | Read-only current, voltage and fuse state where supported; stale/offline/missing measurements unavailable; derived watts labelled |
| More | Dim display, read the web address, lock touch controls, or inspect a single powered controller | Admin-gated cue and network setup; complex setup stays on web |
| First boot/recovery | See setup instructions, access method and numeric address | QR code as a convenience; readable address always available |

The panel does not need to display a pixel preview of the lighting content. The first graphical vocabulary is cue icons, status symbols, progress/state indicators and intensity controls. User-supplied artwork is deferred until asset storage and decoding budgets are measured.

Control screens are fixed and do not scroll. More > Admin settings also supports local cue setup. Cue/media/controller lists and the admin language list may scroll; long confirmations, member results and monitoring use paging. One controller is selected automatically. Groups are web-configured named target presets, with no panel discovery or group setup. More offers the explicit admin-gated network exception. See [venue operation](VENUE-OPERATION.md).

## Touch rules

- Design for single-finger taps and drags. No essential action requires a swipe or long press.
- Minimum interactive target: 48 × 48 px; primary navigation and destructive output controls are larger.
- Cancel a tile action when the user drags off it. A wake touch only wakes the display.
- A per-target pending action blocks accidental duplicate activation. A new explicit command may supersede queued work under the scheduler rules.
- Slider values coalesce to the newest unsent value, at most 5 dispatches per second per target, with a final release value. This is a rate target to test.
- Show group membership/count in context before activation. Blank outputs for a group requires an explicit confirmation naming that group.
- Locking the touch surface prevents accidental operation. It is not a substitute for web authentication.

## State language

| Label | Meaning |
| --- | --- |
| Ready | Controller reachable and required media/capabilities validated recently |
| Sending | Work is queued or in flight |
| Accepted | Transport and protocol response accepted the command; relevant state is not yet verified |
| Verified | A response/readback supports the displayed mode/media/intensity, with timestamp |
| Partial | Group members have different outcomes; open per-device results |
| Unknown | A command may have reached the controller but its outcome is uncertain |
| Offline | Current reachability failed; retain last observation with age |
| Unavailable | Missing media, authentication, capability or configuration blocks the action |

For a group, show Verified only if every member is verified. Never animate a global success state merely because one request succeeded.

## Browser configuration

Proposed sections: Setup, Network, PixLites, Groups, Panel pages, Display, Firmware update, Backup, Diagnostics. Network remains available after onboarding for changing Ethernet DHCP/static IPv4, subnet mask, gateway, DNS and hostname. PixLite credentials belong in PixLites. Layout editing offers built-in icons, colour selection, labels, ordering and media mappings alongside a square preview.

Edits remain a draft until **Save to panel**. Validate the complete configuration, show the affected assignments and publish it atomically. Preview is synthetic and must never send PixLite commands. Saving a cue, importing a backup or refreshing discovery must never start playback. Network drafts use a separate **Apply network settings** operation, followed by **Keep these settings** through the new connection or timed rollback. See [network configuration](NETWORK.md).

Most configuration is performed in the browser. More > Admin settings > Network settings allows the panel IP/subnet and optional routing to be changed with the shared web/local admin passcode, generated on first use or factory reset. Automatic DHCP with AutoIP fallback is the default. Normal touchscreen unlocking does not grant network permission.

## Local menu transitions

The offline candidate uses a 160 ms, 10-pixel directional entry for changed
menu sections, with a stationary bottom navigation bar. Returning toward an
earlier section reverses direction. Dialogs retain the separate fade/dim
presentation. Startup, lock/wake, first-use setup and modal-covered changes do
not trigger menu slides. Telemetry and slider rerenders do not replay movement.
Reduced-motion preference removes the menu animation. Controls have no animation
lockout, delayed action, duplicate outgoing DOM or added input interception.
This source change awaits normal/reduced-motion browser validation and does not
establish embedded rendering performance.

## Wake transition candidate

The wake screen fades in over 200 ms when first shown. Touching it consumes
that touch, fades an inert, accessibility-hidden visual copy out over 160 ms,
and reveals the controls or passcode screen over a further short overlap
(240 ms total). Repeated panel touches and keys are consumed during that overlap.
The bottom navigation stays stationary. Reduced motion wakes immediately.
There is no delayed state mutation or completion callback that could override a
newer lock, sleep, reset or profile. The single visual copy is discarded on the
next panel render and cannot dispatch an action. Only opacity is animated;
no blur, zoom, video or extra image asset is added. This remains unbuilt and
unvalidated source, not physical-panel performance evidence.

## Shared touchscreen motion system

The source candidate applies common 160/200/240 ms timing tokens and one easing
curve across menu entry, cue paging, context fades, dialogs, wake and lock return.
Changing an area, media tab or control mode fades the destination. Admin,
network-field, confirmation and results subpages use stable navigation keys.
Closing a dialog or unlocking reveals the underlying page with the same fade.
Splash entry and startup handoff use the same visual language while preserving
readiness and security gates. The bottom navigation never slides with content.

Navigation keys exclude PINs, address edits, slider values, live telemetry and
translated headings. Repeated updates therefore do not replay a page animation.
No outgoing copy is retained for protected dialogs or authenticated editors.
The wake-only copy and its first-touch guard remain as documented above. Reduced
motion disables the added transitions. Current-source normal/reduced-motion
coverage is prepared but has not run; the assessment preview is still older.

## Scrollable lists without scrollbar chrome

The touchscreen, web editor, sidebar, application dialogs, language picker and
Simulator controls hide native scrollbar tracks, thumbs and arrow buttons.
Existing overflow and focus behaviour remain unchanged, so lists retain touch,
wheel, trackpad and keyboard scrolling. Range controls for intensity, colour
channels and brightness are unchanged. The browser document keeps its normal
page scrollbar. Only the existing allowed touchscreen lists can scroll; hiding
the chrome does not make fixed pages scrollable. Current-source cross-browser
verification remains part of the deferred suite.
