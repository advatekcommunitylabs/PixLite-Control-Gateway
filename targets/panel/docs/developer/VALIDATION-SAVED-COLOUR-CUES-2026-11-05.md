# Saved Colour cue candidate validation

This increment adds single-controller Colour cue editing to the installed web workspace and native administrator screens. It is a firmware candidate, not hardware acceptance. No panel or controller write was performed during these checks.

Schema 11 preserves schemas 1 through 10 through in-memory migration and adds fixed, bounded pixel-layout and Colour metadata. Assigned white channels retain semantic warm/cool values. Execution maps them to the controller's current assigned order, blocks assigned/unassigned mismatches and uses the existing fresh-layout verification and captured confirmation before output.

## Completed local checks

- Strict TypeScript, all 907 catalogue entries and 86 unit tests passed.
- The full offline suite passed: 3,084 browser checks; 4,752 host/device responsive layouts and 99 Simulator layouts; 366 responsive interactions; 396 guide layouts and 24 guide flows. Its disposable previews closed normally. Current offline runtime artifacts matched the full-suite artifacts byte for byte after an installed-only copy change.
- Six installed Colour cue browser contexts passed across Chromium, Firefox and WebKit at desktop and mobile widths. They checked explicit layout reads, selection-only controls, exact semantic values, Save/reload, cue isolation and refusal of an injected Live action without output.
- Existing installed cue-style, Live/Blank cue, discovery/setup, credentials, outputs, signed-update interface, backup/restore, observation, Colour and intensity fixtures passed. Every request was intercepted. These are browser interaction checks, not device API or OTA acceptance.
- Production C profile, protocol, authentication, web admission, network, observer and OTA host fixtures passed. The maximum escaped 48-Colour-cue profile measured 26,301 bytes against the 32 KiB request limit.
- The native LVGL host suite passed within its unchanged 96 KiB heap. The Colour fixture covered sixteen saved controllers with long model names, a hidden optional Colour page, draft staging, persistence, reorder/removal, cancellation, stale access and one separately confirmed fake output. Rendered frames and a wheel pixel were checked. About 9.8 KiB remained free before that frame in the host fixture.
- The pinned SDK partition and NVS tools round-tripped maximum schema 7 through 11 records plus replacement space in the dedicated 256 KiB partition. Schema 11's maximum record is 12,444 bytes. The original 24 KiB capacity fixture was refused.
- ESP-IDF 5.5.1 compiled the Ethernet-only candidate. The unsigned app is 1,376,256 bytes. Configuration, partition table, bootloader and initial OTA metadata remained byte-identical to the preceding candidate. All 47 overlay inputs matched the SDK.

## Findings addressed

Long controller labels and a retained hidden administrator keypad exposed allocation peaks. Picker captions now bound model text while preserving full addresses and stored names. Successful sign-in releases the hidden keypad buttons; opening sign-in reconstructs them. Repeated editor visits retained their free-memory baseline. The wheel descriptor is explicitly zero-initialized after the host build exposed nonzero header fields with the prior initializer.

An intensity fixture observed a browser request event before its route handler recorded the payload. Its assertion saw three writes where it expected four. The fixture now waits for the intercepted-payload observation before asserting the count. The six-context rerun passed. Product output behaviour and assertions were retained.

## Remaining acceptance

The candidate has not been flashed. Current full-flash backup, identity/settings preservation, inspection of the new storage range and the initial wired partition migration remain required. USB enumeration is unresolved. Actual NVS persistence, signed upload/activation/rollback, wired recovery, controller TLS/output, physical LCD rendering and final calibration remain hardware gates. ADAR still needs an allocated panel identity and discovery proof in an unchanged Assistant. Groups, remaining shared mock settings and protection policies remain separate parity work. Main and release acceptance remain open.
