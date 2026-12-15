# OSC input proposal

The fixed numbered cue subset is implemented. The intensity controls below remain a proposal. See [Numbered OSC cues](../OSC-CUES.md) for the active address and commissioning contract.

## Proposed interface

| Address | Argument | Intended action |
| --- | --- | --- |
| `/screen/cue/1` | None | Trigger saved cue mapping 1 through the existing cue dispatcher |
| `/screen/cue/1` | Float `1.0` or `0.0` | Optional button compatibility: press triggers, release does nothing |
| `/intensity` | One finite float from `0.0` to `1.0` | Set programmed intensity for all explicitly included saved controllers |
| `/intensity/release` | None | Return intensity priority to the live input, preserving the stored factor |

These are application address choices, not predefined OSC methods. Map numbers to saved cue IDs, not the current screen or an array index. Deleting/reordering a cue must not silently retarget an existing address. Retired mappings should report unavailable until deliberately reassigned. Show each cue's mapping in its editor and provide a concise mapping export for commissioning.

A new OSC settings section would provide an explicit enable switch, configurable UDP port, allowed sender addresses and a fixed all-controllers target list. Leave it disabled on upgrades. Source-IP filtering reduces accidental use but is not strong sender authentication; ordinary OSC/UDP should be treated as trusted-LAN control. Remote input must not grant Admin, network, reset, firmware or credential access.

## PixLite intensity semantics

The supplied Advatek Lighting *PixLite Mk3 API v1.9*, V20260617 (17 June 2026), section 7.11, page 97, Table 68 defines `progInt` with `out`, `op`, `fc` and `durMs`. The live scaling factor `fc` ranges from 0 to 255. Map a valid normalized OSC value with `round(value * 255)`, not a configuration percentage. Preserve the raw factor for dispatch and show a rounded percentage as a presentation value. NaN, infinity, extra arguments and values outside the range must fail without output.

Use the existing programmed-intensity path and explicit priority policy. `HiSet` combines the factor with programmed-priority selection; `Set` alone changes the factor and does not necessarily override live priority. Release uses the existing low-priority operation. Document that zero dims intensity; it is not the controller's Blank mode, power off, or a change to screen brightness. Explicitly choose whether supported Aux outputs participate; do not silently apply pixel intent to every auxiliary port.

The same reference says an accepted `progInt` response has no result object and describes subsequent `statusChange` notifications. An accepted request is therefore not an independent observation of the final output. Match fresh readback against the requested factor and priority before showing a confirmed result. A multi-controller change is a set of independent operations, not a synchronous transaction.

## Shared dispatch and display

Route OSC and touch through one validated action service. Resolve the saved cue ID against a captured profile revision, then revalidate identity, current Operator access, clock, live catalogue, output capability and protection immediately before dispatch. Preserve exact per-member files for group cues. Hidden, missing, disabled and unverified cues fail closed. Remote triggers must not bypass confirmations or the operator lock. Initially reject protected cues and display a local-confirmation-required result; a later remote authorization policy needs separate review.

Display the cue name and source `OSC`, followed by pending, accepted, confirmed, partial, failed or uncertain status. Use the existing result view for each controller. Do not mark all devices successful because one accepted the command. Highlight the cue after fresh matching state, retaining an explicit uncertainty indicator otherwise. External controller changes must update the same observed state. Do not label a cue active merely because it is the last one requested.

Keep the current page and any keyboard, confirmation or Admin draft stable. An optional follow-remote-cue preference can reveal its page only when the normal operator view is idle and unlocked. The display must not wake and dispatch a second action. Browser preview remains output-disabled; its live status comes from the panel's observed state rather than optimistic simulation.

## Bounded receiver design

Start with single immediate messages only. Reject bundles, future scheduling, wildcard addresses, malformed padding, unknown types and oversized packets, and document this restricted OSC subset. A proposed initial bound is 1024 bytes per packet and eight pending cue requests. Confirm limits on ESP32-S3 before acceptance.

Retain one in-flight controller operation per target. Coalesce intensity updates to the newest desired factor, with a measured maximum dispatch rate, rather than queueing an unbounded slider stream. A cue must not be displaced by a later intensity update without a reported result. Do not automatically replay commands after reconnect or retry an uncertain write. Do not persist every fader movement to flash. UDP does not provide the application with exactly-once command execution; document duplicate and loss behavior.

## Implementation order and acceptance

1. Extract the smallest shared cue/intensity dispatcher without changing existing touch behavior; preserve the current single-use confirmations.
2. Add pure bounded OSC decoder and mapping tests. Cover network byte order, alignment, malformed lengths/types, NaN, range bounds, deleted mappings and profile changes.
3. Add authenticated configuration and a disabled-by-default UDP adapter. Bind only the Ethernet interface. Retain Ethernet-only networking.
4. Add per-controller activity/readback to native and web status. Test touch, remote and external changes against the same state model, including partial and unknown results.
5. Qualify a separate live scope: verified A4-S/E16-S baselines, trusted sender, bounded cue and intensity commands, exact restoration and independent stop. No such scope has run for this proposal.

## Sources

- Matt Wright, [OpenSoundControl Specification 1.0](https://opensoundcontrol.stanford.edu/spec-1_0.html), 26 March 2002, sections Atomic Data Types, OSC Packets, OSC Messages and Temporal Semantics. Defines typed messages, big-endian values, four-byte alignment and UDP datagram representation. It does not define this panel's addresses or access policy.
- Advatek Lighting, *PixLite Mk3 API v1.9*, V20260617, supplied versioned reference: section 7.7.3 (playback), section 7.11/Table 68 (programmed intensity), section 7.14.1.1 (status). These remain the protocol authority; existing fixtures do not establish physical behavior.
