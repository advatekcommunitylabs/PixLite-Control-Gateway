# Disconnected controllers and deleted media

The offline browser mock distinguishes connection loss from a confirmed media deletion. These are interaction fixtures, not live polling or hardware evidence.

## Connection states

A lost response immediately pauses output commands to that target and dependent groups. Status presentation is debounced separately from command eligibility:

| Time since first missed response | Presentation while failures continue |
| --- | --- |
| Less than 3 seconds | Hold the last confirmed Online label; no reconnect notice |
| 3 to 15 seconds | Reconnecting |
| 15 seconds or longer | Offline |

Short response bursts do not reset the first-loss deadline. Recovery needs two seconds of stable responses before controls resume, cached media refreshes and Online returns. Hold the existing status during that recovery check, without escalating to Offline just as successful responses return. Another failure before two seconds resumes the same outage clock.

The last confirmed Online label during the initial debounce is not proof of current reachability. Commands remain blocked immediately and telemetry becomes unavailable. Status changes use a 240 ms crossfade for panel, notice and badges in browsers supporting view transitions, with colour transitions as a fallback. Reduced-motion preference skips the crossfade and nonessential transitions. Reconnecting to Offline keeps the notice in place without a layout jump. The saved controller, cue mappings, editor and cached file list remain available for an indefinite disconnect. Other controllers remain usable independently.

Device views identify playback and intensity as last known while disconnected. Power and fuse readings become unavailable immediately; the grace period does not extend the validity of telemetry. A status notice names the affected controller. Disconnecting does not redirect setup, reset configuration, blank outputs or erase media.

Two stable seconds after reconnection restore availability and refresh the media list. It never replays a blocked or uncertain action. In-flight connection loss still produces an Unknown result, independently of the grace label. The real implementation must use successful status observations, bounded polling and per-target backoff; no live transport exists here.

## Media reconciliation

Only a successfully refreshed, complete file list confirms that a scene or playlist has been deleted. A failed request, malformed or partial response, unknown storage status, missing microSD card or lost connection must not be converted into a successful empty list. Retain the previous list and identify it as cached until a fresh read succeeds. A valid, complete empty list is distinct from an unknown list.

The native scene browser and cue media picker keep the selected controller's last complete list while the screen is open. During refresh, after a failed read or when Ethernet drops, the cached list remains visible with Play and Use selection disabled. A complete refresh replaces it, including when the controller reports zero files. Changing the selected controller, closing the screen or changing the saved profile clears that view's cache. Host touch fixtures exercise failed and empty reads and target changes. Physical reconnection and cue hiding after a confirmed deletion still require separate verification.

Complete native catalogue reads also reconcile file-bound operator cues for the selected controller. A cue whose exact filename is absent from the visible list is removed from the grid, while its saved label, visibility choice and binding remain intact. Another complete read can restore it. Failed reads and missing cards retain the earlier availability decision. The installed preview applies the same rule to complete controller-verification results and marks an unavailable binding in the cue editor. Availability is held in memory for the current profile and credentials. These views update from foreground reads. Continuous polling and physical reconnection timing remain open.

After confirmed deletion:

- Remove the file from scene/playlist selection on the panel and web interface.
- Hide an operator cue if any required member binding is unassigned or absent. A group cue requires a valid file on every member; a partially valid group is not silently reduced to fewer controllers.
- Keep the saved cue, name, ordering and mappings in the web editor. Show the missing controller and filename so the user can repair it. General Save or import does not play, delete or reassign anything.
- Compact the visible cue grid without empty tiles. Blank and Live commands remain unless explicitly hidden by the user.
- Recheck availability at dispatch and completion. A deletion during a simulated dispatch fails the affected member and preserves the other member's result, with no resend or rollback of output commands.

Restoring a file with the same name makes a valid cue available again without automatically playing it. A name match is not proof of unchanged file contents. User visibility choices still apply.

## Try the fixtures

Open **PixLites** and choose **Simulate offline**. The first three seconds stay quiet, then Reconnecting transitions to Offline at 15 seconds from first loss. Use **Simulate online** to reconnect; wait for two stable seconds. Toggle availability during recovery to exercise choppy responses.

Expand **Simulate controller media files** and uncheck a scene or playlist. While connected, this represents a successful refreshed list and removes affected operator cues. While disconnected, it changes only the simulated controller contents; the panel keeps its cached list until reconnecting. Checking restores a fixture file. No actual file is deleted. Runtime fixtures reset on reload or Reset demo; saved cue configuration persists separately.

## Evidence

[Model tests](../tests/mock-model.test.cjs) cover the 3/10/15-second boundaries and two-second recovery, indefinite Offline classification, missing versus unknown lists, group requirements and unassigned bindings. The 24 [browser checks](../tests/mock-availability-evaluate.js) cover both surfaces, uninterrupted setup, independent targets, cached lists, recovery without replay, removed media, retained editor mappings, missing cards and deletion during dispatch. Elapsed-time checks use a controlled clock, including a simulated one-hour disconnect. This is not a physical soak or proof of PixLite polling behaviour.

The 12 [status stability browser checks](../tests/mock-connection-stability-evaluate.js) exercise quiet short losses, retained outage age during flapping, stable recovery, no replay, unchanged notice geometry, a running 240 ms crossfade in the tested browser, and the reduced-motion branch. These use a controlled clock; physical firmware timing remains unverified.

## Demo mode

Sign in to the web workspace and choose **Start cue demo** below the saved
panel preview. Cue taps on the labelled browser preview and touchscreen
demonstrate the saved pages. The panel blocks controller output commands while
Demo is active. Known offline controllers retain their connection labels.
Choose **End cue demo** to return to normal operation. Demo starts off after
reboot and does not change the saved configuration.
