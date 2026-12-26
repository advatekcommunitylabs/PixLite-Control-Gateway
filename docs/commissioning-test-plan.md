# Can a first-time installer assign a cue?

Run this plan on a named candidate build. It describes tests to perform. A row in the matrix is not evidence of hardware support. Keep a result for each board and input combination.

## Start with one task

Give a first-time installer a labelled board, its normal entry page, a compatible switch or touchscreen, and two test PixLites. Ask them to do the following without walking them through the interface.

> Make the entrance control play Welcome on the lobby lights only. Show me how you know the change has been saved. Tell me what will happen when you use the control. Wait for permission before trying it. Then show how you would change it to Evening and get back to the original setting.

Do not name the menus. Ask what they expect before each action. Record the first wrong turn, uncertain wording, backtracks, time to a saved cue, hints and whether they can tell paired, assigned, saved and last played apart. If they need help, record the unassisted attempt first.

Use at least one installer new to the system, one operator taking over a configured system, a keyboard user and a native Arabic reader. People may cover several roles. Rotate board order to separate learning the first interface from recognising familiar controls. Include someone unfamiliar with Zigbee.

## Bench preparation

- Start offline. Use simulated USB, network and playback until the equipment owner confirms devices and scope. Use an isolated, low-output test rig for deliberate live checks. Follow the exact [contact board guide](../targets/contact/docs/HARDWARE.md). Have a safe way to return to the original output.
- Record board label and revision, firmware, build commit, controller models and firmware, switch model and firmware, browser version, viewport, interaction mode and locale. Keep credentials, captures and real configuration files out of Git.
- Label two PixLite Mk3s Lobby and Stage. Put Welcome.scn on both with visibly different test content. Put Evening.scn and a playlist on Lobby only. Save the original configuration and confirm which backup and recovery path applies.
- Stop immediately for unexpected light output, a wrong device, an unintended save, cross-board restore, or a prompt to flash an already configured unit during normal setup. Capture the last safe step and the actual result.

## Hardware and switch matrix

| ID | Device and input | Exercise | Pass condition |
| --- | --- | --- | --- |
| Z1 | SONOFF Dongle-M MG24, SNZB-01P | Pair, wake, learn one press, leave it unassigned, reconnect and assign Welcome. Repeat with double or long presses only if observed. | Pairing and learning run nothing. An unassigned press stays visibly incomplete. Each supported gesture fires only its own cue. |
| Z2 | Dongle-M, IKEA TRÅDFRI E1743 | Learn On and Off separately. Test a single tap and a mapped double tap. Check an asleep remote and then wake it. | No extra single action for the mapped double tap. A failed scan does not erase saved assignments. |
| Z3 | Dongle-M, multi-key Zigbee remote under evaluation | Record actual endpoints, learn two identical gesture types on different keys, rename and reconnect. | Distinct reported events retain distinct assignments. Report indistinguishable keys as unsupported. Never infer support from the key count. |
| T1 | Portworld YC-SM43P 395HSD | Add a PixLite, open Panel pages, assign a tile, preview, save and reload. Test the locked screen, protected cue, cancel and expiry. | Preview produces no playback. Protected playback requires its own confirmation. Expired or cancelled prompts do nothing. |
| T2 | Same panel, group of two | Try the shared filename, then a file absent from Stage. Disconnect one member. | Show individual outcomes. No substitution, false success or automatic retry. Group Blank requires confirmation. |
| C1 | Waveshare ESP32-S3-ETH, momentary contact | Choose an allowed GPIO. Save with No action, then assign close only. Test a press, bounce within debounce, hold and release. | The empty mapping is incomplete. One valid close triggers once. An unassigned release does nothing. |
| C2 | Same compact board, maintained switch | Assign different actions to close and open. Repeat with normally closed polarity. Boot with the switch held. | One intended action per debounced transition. Boot does not replay the active level. |
| C3 | Waveshare ESP32-S3-ETH-8DI-8RO, isolated contact fixture | Exercise DI1 and DI8, then two independent channels. Attempt a duplicate terminal. | Labels match the enclosure. Each action targets the intended controller. Duplicate assignments cannot save. |
| C4 | Both contact boards, relay contact from an external automation system | Test a pulse shorter than debounce and a stable pulse longer than debounce. Repeat after controller loss. | Short noise is ignored. Stable transitions behave like the equivalent physical switch. No stale playback on recovery. |
| O1 | OSC sender with Dongle-M or panel | Allow one sender, map /pixlite/cue/1, then try another sender and an unmapped number. | Only the authorised, mapped message runs its cue. Check each gateway separately before sharing a network. |
| H1 | Existing Zigbee or Z-Wave hub with a supported OSC bridge or compatible relay output | Trigger one scene from the hub through O1 or C4. Restart the bridge. | No duplicate events or replay on startup. Record the bridge and route. Do not treat this as native Z-Wave inclusion or direct radio support. |

## Cross-board failure checks

1. Use a fresh board, then a configured one. Verify model choice, route back and the distinction between configuring, updating and recovering. Try a different board's backup without applying it.
2. Start on DHCP. Where static setup is supported, try an incomplete address, change a field after confirming, then apply a valid address. Verify reachability at the new address and recovery on failure. Check only the connections that board offers.
3. Move Lobby to a different IP. Put a different test controller at its old address. Confirm identity before playback. Disconnect and reconnect Ethernet during discovery. Incomplete reads must not erase the media list or replace a controller by IP.
4. Remove the selected file from the test catalogue. Check that the mapping remains repairable. Reintroduce it. Interrupt a save acknowledgement and verify by reloading before any retry.
5. Confirm changing pages, editing a name, saving, importing, booting and reconnecting never issue a playback command. Check the editor warns before a control that can affect real outputs.

## Browser and accessibility checks

Use the staged customer preview, the embedded contact HTML, the installed panel web build and the SONOFF Ethernet workspace. Record host simulations separately. Use desktop Chrome and Edge for supported USB paths. On other browsers verify the guidance and use Ethernet pages where available.

| Layout | Checks |
| --- | --- |
| 320 x 568 and 390 x 844 | Reach every action with no page overflow. Open the keyboard, select a long filename, recover from a missing field and return to Save. |
| 640 x 360 and 844 x 390 | Rotate mid-edit. Keep the draft, selected target and focus. A sticky header must not cover the active field. |
| 768 x 1024, 1024 x 768 and 1440 x 900 | Try touch and keyboard. Repeat at 200% zoom and with reduced motion. Try light and dark themes. |
| Arabic and mixed text | Try مدخل ٢, Lobby 1, 192.0.2.42, Welcome.scn and /pixlite/cue/1 together. Check spoken order, digit order, wrapping and copy/paste. Test both directions. Record untranslated surfaces separately. |

Use Tab, Shift+Tab, Enter, Space and Escape without a mouse. Check focus after adding a control, after a refresh and when a dialog closes. With a screen reader, verify that labels, current selection, validation errors and save state are announced without polling noise. Never count a forced RTL layout as translated firmware.

## Record and decide

| Build and case | Device and browser | Expected and observed output | Time, hints and wrong turns | Pass, fail, blocked or untested | Evidence and owner |
| --- | --- | --- | --- | --- | --- |
| | | | | | |

Report unassisted completions as a fraction of attempts per board. Repeat a confusing task with a new participant after changing it. Treat any wrong-target playback, unexpected command, lost configuration or inaccessible primary action as a release blocker. Keep hardware qualification separate from browser and host results.
