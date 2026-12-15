# Implementation notes moved from the user guide

These notes preserve the engineering details removed from the guide on
25 October 2026. The implementation contracts linked below remain authoritative.
No feature, permission boundary or hardware support has changed through this
documentation edit.

## Current implementation boundary

The web SPA and touchscreen preview are offline browser interactions. Discovery,
virtual-device creation, media polling, output results, telemetry, restarts,
network apply/confirmation and firmware updates are simulated. They do not
contact a PixLite, change the host network adapter or install panel firmware.
There is no panel firmware release or qualified board profile.

The guide's action instructions describe the interface flow, with a shared
browser-preview notice. Initial installation availability stays explicit in the
user installation and maintenance pages. Hardware component identity, SDK,
schematic, service-port access, boot sequence, flash offsets, conformity evidence,
power and mounting qualification remain in [Hardware](../HARDWARE.md) and
[Installation readiness](INSTALLATION-READINESS.md).

## Network and administrator sessions

See [Network](../NETWORK.md) and [Admin and cues](../ADMIN-AND-CUES.md).

- Web administration and local administration use the same credential but have
  separate sessions. The optional operator screen-unlock credential is a
  different role and cannot authorize network or admin changes.
- First-use and factory-reset mock profiles generate a six-digit initial admin
  code, shown only on the unlocked local panel. The example venue uses `0000`
  solely for repeatable demonstrations. A custom admin code is not displayed.
- Network validation covers usable IPv4 hosts, contiguous masks and compatible
  routing. Duplicate-address detection is not established by form validation.
- Configuration Save does not apply panel networking. Network candidates have
  their own authenticated Apply/confirm flow and 120-second rollback window.
  Expiry/logout discards unconfirmed changes. Browser guards do not implement
  native server authentication or protected credential storage.
- Backups exclude credentials and verifiers. Protected screen-lock settings
  require code re-enrollment after import.

## Media catalogs, visibility and groups

See [Connection and media](../CONNECTION-AND-MEDIA.md),
[Visibility](../VISIBILITY.md) and [Admin and cues](../ADMIN-AND-CUES.md).

Show all scenes operates on the polled Scenes list, not cue generation. Complete
catalog reads can establish deletion; failed or partial reads, disconnection
and missing microSD do not prove that a file was deleted. Retain cached media
and saved mappings for repair while hiding invalid operator choices. Display
friendly names without extensions and retain exact protocol filenames in bindings.

Groups are configured target selections. Each member receives a separate
instruction and has a separate outcome. Group control is not synchronized
playback. Selection, preview, Save, import, startup and reconnect must not issue
an output action. Uncertain writes must not be automatically replayed.

## Connection-state timing

See [Connection and media](../CONNECTION-AND-MEDIA.md).

| Transition | Contract |
| --- | --- |
| Brief loss | Suppress connection warnings for the first three seconds |
| Reconnecting | After the initial hold, until 15 seconds from first loss |
| Offline | At 15 seconds from first loss |
| Recovery | Require two stable seconds before clearing a fault |

Crossfade status changes and respect reduced-motion preferences. Saved
configuration and cached media survive loss of connectivity. These timing
values are implementation policy, not setup choices for venue workers.

## Capability-dependent controls

See [Venue operation](../VENUE-OPERATION.md) and [Color page](../COLOUR-PAGE.md).

- Aux intensity requires the selected port to be an output on every target.
- RGB/RGBW/RGBWX layouts must be known and compatible. RGBCCT requires explicit
  W/X warm/cool role mapping; never infer wiring from model names or protocol order.
  Block incompatible groups rather than silently dropping channels.
- Wheel/sliders remain preview-only until Apply. Return to Live changes playback
  mode and preserves manual intensity overrides. Release override restores the
  applicable configured live-intensity source, not a forced 100% value.
- Power monitoring depends on verified supported powered A-Series capabilities,
  not editable controller labels. Renaming an E16-S cannot add power monitoring.
- Current bars use a 0 A to 7 A display scale, not an adjustable trip setting.
  Calculated watts require valid pixel-output voltage and current, not PSU input
  measurements. Combine bank voltages only when all raw readings are known and
  equal. Missing, stale or disconnected telemetry cannot become healthy zeroes.
- Keep power monitoring read-only, without a fuse-reset action. Diagnostics
  restart remains a confirmed, admin-gated simulation in the mock.

## Protection, display and language

See [Protected actions](../PROTECTED-ACTIONS-AND-PALETTES.md),
[Display and lock](../DISPLAY-AND-LOCK.md), [Startup](../STARTUP.md) and
[Localization](../LOCALIZATION.md).

File protection must follow the selected scene/playlist through direct playback,
alternate cues and group bindings. Command rules and cue prompts cannot suppress
mandatory file policies. Group Blank always requires confirmation. Confirmations
are not authentication; preserve captured action values, dispatch revalidation,
single-use expiry and the 30-second confirmation lifetime.

Artwork is prepared locally for the 480 × 480 screen. Startup prepares local
resources behind a readiness gate and must not wait indefinitely on offline
controllers. Browser boot timings do not measure physical panel boot performance.
Wake and lock timers are independent, and wake must not trigger a cue. Native
resource limits and rendering qualification remain developer work.

An authenticated language choice updates the shared web/touchscreen setting only
when conflicting save, network and update operations allow it. Signed-out choices
are browser-view preferences only. User labels, filenames and custom messages
are preserved rather than translated. Palette uploads remain bounded and
draft-first; factory reset restores Advatek orange.

## Local preview and build details

The Simulator and device SPA share preview state only on the same origin.
The guide tells users to open Device interface from the Simulator; maintainers
must preserve that link and path behavior. Example-device creation now lives
only in Simulator. Host fixtures must stay outside release artifacts, as specified in
[Mock device creation](../MOCK-DEVICE-CREATION.md).

The [guide build instructions](../../docs-site/README.md) retain npm commands,
Vite packaging, local preview ports, screenshot provenance, CSP handling and
browser-check instructions. The guide site is separate from the embedded asset
package, and no developer documentation is added to its page manifest.

Browser tests do not establish native display/touch behavior, power consumption,
electrical safety, certification, physical output, recovery or device transport.
Keep those limits in developer validation records rather than repeating them
through every user task.
