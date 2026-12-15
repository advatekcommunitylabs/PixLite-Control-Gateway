# Numbered OSC cues

Send a UDP message to the wired Touch Panel address on its configured OSC port. Firmware that reports `oscVersion: 1` accepts `/pixlite/cue/1` for the first saved mapping, `/pixlite/cue/2` for the second, and so on up to 32 on Gateway builds. `/screen/cue/N` continues to address the same saved mapping. Send an empty OSC argument list or a single integer or float `1`. A zero release, a bundle, or an unknown number has no effect. [OSC 1.0 specification](https://opensoundcontrol.stanford.edu/spec-1_0.html)

## Commissioning

OSC starts disabled. Save a panel cue first. Open **Network → OSC input** in the browser workspace, select **Refresh**, then enable OSC. Enter the sender’s IPv4 address and a UDP port. Preview the cue numbers before saving. To update the numbering after editing the cue list, select **Rebuild cue numbers from panel order** and review the preview.

The panel keeps existing OSC bindings when you move cues or change the sender or port in the browser workspace. A deleted, hidden, missing or unassigned cue has no effect.

For API clients, send `X-Advatek-Profile: 1` and the administrator authorization to `/api/osc` on the panel’s origin. `GET` returns the UDP port, sender, saved profile revision, cue IDs in OSC address order and `oscVersion`. `PUT` takes `port`, `sender` and `revision`. It snapshots the saved profile’s cue IDs in page and cue order. On firmware that advertises `X-Advatek-Osc: 1` in `/api/profile`, include `"keepBindings":true` to retain the previously saved slots. Send `port: 0` and an empty sender to disable OSC.

OSC accepts packets from the configured IPv4 sender on wired Ethernet. Use a trusted network. The touchscreen lock blocks local taps. Enabled OSC continues while locked, without opening the panel or displaying the selected page.

When unlocked, an accepted cue opens its page, closes Colour and replaces an unconfirmed local action. Pending colour edits are discarded. A write already in progress can settle before the latest OSC cue runs. The queued cue expires after 15 seconds or when its configuration or authorisation changes.

Single and group cues use the same controller identity checks and readback as touchscreen playback. The physical confirmation option does not apply to OSC. Check Last action for skipped or unconfirmed members. A failed group colour compatibility check can still block the whole colour change.

After restarting the panel, wait until the target controller is online before sending a cue. The panel's `/api/observations` response reports the controller's state. Send a new message after it comes online if a cue was sent during startup.
