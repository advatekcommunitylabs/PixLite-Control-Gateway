# Web, native UI and firmware boundary

Draft application contract, 27 October 2026. These are required semantics,
not implemented endpoints, a wire schema, firmware or a BSP. The current SPA
remains offline. This document adds no runtime dependency or transport.

## Ownership and operations

The browser renders configuration; a future native graphics task renders the
480 x 480 screen. Firmware owns authorization, validated settings, persistence,
Ethernet and bounded PixLite clients. Neither renderer owns controller truth.
Network callbacks publish immutable state rather than mutate native widgets.
No browser runtime or Node process is planned on the panel.

The [strict types](../../mock/types.ts) and [runtime model](../../mock/model.ts)
are behaviour references. Browser-only backup markers, Simulator fields, local
storage and simulated credentials are not production formats or authentication.

| Operation | Required input | Device-side result and invariant |
| --- | --- | --- |
| Read state | Saved target IDs and view | Capability/source/age-labelled observations; no output |
| Validate draft | Bounded untrusted candidate and base revision | Field errors or normalized candidate; no save/apply/controller I/O |
| Save settings | Valid candidate, base revision and live admin session | Conflict or atomic new revision; no network activation or cue |
| Apply network | Separately authorized validated network candidate | Persistent pending marker, apply, authenticated confirmation or rollback |
| Request action | Exact targets, captured values, revisions, deadline and required confirmation | Per-target queued/accepted/verified/failed/unknown outcomes; no implicit retry |
| Begin update | Authorized explicit upload and compatible release metadata | Maintenance, actual verification and boot outcome; no cue replay |

Route names, serialization, version negotiation, trust provisioning and limits
need implementation review. Do not add guessed server routes to the offline mock.

## Command and state boundaries

Capture an operation ID for correlation, a monotonic dispatch deadline, target
membership/identity and action values. IDs do not authorize retries. Any future
deduplication must return a recorded result without redispatch, with explicitly
reviewed retention and reboot behaviour.

At dispatch, recheck session/confirmation expiry, configuration revision, target
identity, capability and media. Changing pages or selection cannot retarget an
in-flight action. Preview, slider staging, save/import, boot, reconnect and
discovery cannot create commands. Apply is explicit; release invalidates unsent
intensity values.

Preflight all group members before dispatch. Afterwards retain each outcome,
without automatic lighting rollback or a synchronization claim. Protocol
acceptance, matching readback and observed physical output are separate evidence.

Keep requested and observed values separate, with timestamps. Distinguish
unsupported, unknown, stale, disconnected and real zero. Capabilities control
RGB/W/X, Aux output and power monitoring. Bank voltage does not establish
per-output voltage support or calculated watts.

Only a complete successful catalogue establishes deletion. Retain cache on
failed/partial reads or missing media. Keep raw filenames and identities
separate from friendly or shortened labels.

## Persistence, secrets and lifecycle

Use one authoritative configuration revision, staged edits and conflicts.
Validate migrations before atomic commit and retain a recoverable prior
representation through interrupted writes and application rollback. Storage
layout and schema version remain review decisions.

Web and native admin share the administrator credential with separately bounded
sessions. Operator unlock is a distinct role. Backups/logs/diagnostics cannot
contain secrets, verifiers, sessions or initial admin codes. Firmware enforces
authorization independently of browser controls and rechecks it at asynchronous
completion.

Ethernet is the only network path. No Wi-Fi provisioning, scanning or recovery.
Controller HTTPS validates identity and trust, without implicit plaintext or
disabled-verification fallback. Panel web TLS/provisioning remains a separate
decision, not solved by a passcode.

Port the [host policy examples](PRE-HARDWARE-READINESS.md) using deterministic
fake clocks, failing storage and fake clients before adding controller transport.
Then qualify the real server, renderer, drivers and PixLite paths separately.
Preserve zero output on lifecycle/configuration events and uncertain-write
handling throughout.
