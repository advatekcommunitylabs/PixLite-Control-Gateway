# Validation and evidence

The [4 November 2026 bring-up](HARDWARE.md#bench-bring-up-4-november-2026) records display, five-point touch and wired Ethernet results from one Portworld panel. The matrix below defines the broader product qualification gates. Hardware tests require an identified target and an authorised test sequence.

| Gate | Required checks | Evidence to retain |
| --- | --- | --- |
| Hardware identity | Exact revision, LCD/touch/Ethernet drivers, memory, power and recovery | Revision record, SDK/source versions, photographs with private identifiers removed |
| Protocol fixtures | ADAR header/length/endian failures; v1 negotiation; auth failure; HTTP success with API error; missing/oversized/malformed media | Host test results against synthetic or approved redacted fixtures |
| Panel ADAR responder | Existing discovery response schema, wildcard/exact family/OEM filters, MAC ranges/exclusions, request source-port routing and independent client/responder roles | Pure packet fixtures plus isolated normal-mode Assistant row with exact version; follow [responder qualification](ADAR-RESPONDER.md) |
| Assistant integration | Correct identity and no duplicates after network change; embedded HTTPS/trust tested separately; unsupported actions leave state unchanged | Distinguish list visibility, embedded configuration and native management; no protocol/Assistant changes or developer trust bypass |
| Scheduler | Two target queues, fair scheduling, deadline expiry, supersession, release cancellation, offline backoff, uncertain write | Deterministic fake-clock/fake-client tests; zero replay on reconnect |
| Group policy | Missing member/media prevents preflight dispatch; mid-dispatch loss causes Partial; no rollback; mixed intensity | Per-member trace and rendered outcomes |
| Configuration | Schema migration, dangling references, oversized import, credential redaction, interrupted save, preview isolation | Reboot/readback, invalid-file tests, no PixLite writes on save/import |
| Panel graphics | 480 × 480 layout, long names, all touch edges, colour/text states, wake touch, dimming and lock | Real display images and touch/latency measurements |
| Brand and icons | Canonical palette, text contrast, licensed font fallback, pinned icon conversion and semantic labels | Light/dark web views, physical display review, source hashes and required third-party notices |
| Web setup | Phone/desktop layout, Ethernet DHCP/AutoIP first boot, unconfigured address instruction, factory reset, authentication, CSRF/origin checks, network apply, backup/import | Browser checks on actual firmware, no output side effects |
| Editable networking | Post-setup DHCP/static and credential edits, hostname, apply/confirmation, timeout rollback and interrupted power | Saved/active/pending readback, new-address access, deterministic recovery and zero PixLite writes; complete [network acceptance cases](NETWORK.md) |
| Single controller | Identity/version/status/media reads, then explicit scene/playlist/blank/live/intensity/release operations | Starting state, requested sequence, response and subsequent readback |
| Two controllers | Independent media and intensity; group fan-out; one unavailable member; DHCP change | Exact device/firmware versions, timings, partial outcomes and restoration |
| Resource stress | Display under NVS writes/web loads/reconnects; over-limit responses; 24-hour soak | Heap/PSRAM/largest-block logs, reset counts, display drift observations |
| Packaging | Fresh build, exact board artifact, checksum, illustrated upload and recovery | Reproduce from clean checkout; fresh-user walkthrough |

## Device test procedure

Record identity and current state before operating outputs. Agree the bounded action sequence and an achievable restoration action. Discovery or a successful read does not grant permission for a write. Keep tests on a controlled bench until the relevant safety and functional conditions are known.

After each requested change, inspect protocol errors and read back the relevant mode/media/intensity. Report timeout and uncertainty without automatic resend. Do not claim physical lighting output from an API response alone. If physical behaviour matters, observe it separately and record that evidence.

## Required failure scenarios

- Power cycle the panel while PixLites are playing: no implicit blank, live or replay command.
- Disconnect one PixLite before and during a group cue: distinguish preflight block from partial execution.
- Let a command time out after possible delivery: show Unknown and read back without resending.
- Drag intensity, then release override: stale slider events cannot reapply it.
- Disconnect for more than ten seconds: warnings stay suppressed for three seconds, Reconnecting follows, then Offline at 15 seconds from first loss. Short response bursts do not restart the outage clock; two stable seconds restore Online. Setup and cached lists remain. Other controllers operate independently and reconnect sends no output action.
- Change media externally: distinguish complete empty lists from failed/partial/unknown reads. Deleted media disappears from selections and operator cues, with mappings retained for repair. Refresh after reconnect and revalidate in-flight media without retry.
- Enter wrong credentials or deny a capability: show the specific target error without escalating to Administrator.
- Change the selected target while a request is in flight: its result stays attached to the original target.
- Save config while the panel is active: no output command and no display corruption.
- Boot with corrupt configuration or insufficient memory: controlled recovery and no output command.

## Final release gate: physical LCD colour and brightness

Run this gate after the functional, network, update and recovery gates pass, on the final release image and each supported LCD and board revision. Agree the colour reference, target white point, measurement tolerances, brightness range and viewing conditions before testing. Record the reference, instrument, panel revision, ambient conditions and results.

- Display neutral greys, black and white, colour ramps and representative swatches, including Advatek brand colours and operator cue accents. Measure the LCD with a calibrated colourimeter or spectrophotometer. Verify white balance, greyscale neutrality, clipping and colour error against the agreed reference. Apply revision-specific correction in the native display path where needed, and recheck the final production screens.
- Measure minimum, default and maximum backlight settings and intermediate steps. Confirm the control is usable at low light, increases brightness consistently and keeps text, alerts and colour choices readable. Check for visible flicker or jumps during brightness changes and wake.
- Change LCD brightness through the authenticated Display settings, verify the physical backlight follows the saved value, and check it after reboot, idle/wake and a supported update. Verify invalid settings are rejected and brightness changes issue zero PixLite output commands.
- Document the accuracy limits of the LCD for colour selection. Any claim that the panel previews real fixture colours requires a separate measured comparison with the intended fixture and its channel mapping. Browser screenshots can document layout and palette values. The physical measurements determine this gate.

## Reporting

A future release report must distinguish compile checks, host fixtures, browser preview, physical panel operation, PixLite API readback and observed lighting output. Record tested capacity; do not convert the planned limit of 16 saved controllers into a claim that 16-controller operation was qualified.
