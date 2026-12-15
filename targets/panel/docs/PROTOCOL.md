# Protocol contract

Sources: Advatek Lighting, *PixLite Mk3 API*, API v1.9, document V20260617 (17 June 2026); and *Advatek Discovery and Recovery Protocol*, document V1.0, V20211022 (22 October 2021). See [source provenance](SOURCES.md). These define reference behaviour, not implemented features in this repository.

## Discovery

Use ADAR discovery only, in two roles: a client discovering PixLites and a device responder advertising the panel itself. The source document is labelled V1.0, but its discovery packet tables specify wire version **0x0101**. Do not derive wire bytes from the cover version.

| Field | Reference value |
| --- | --- |
| Magic | Eight ASCII bytes: `DiscProt` |
| Discovery request ID | `0x1201` |
| Discovery response ID | `0x2102` |
| Protocol version field | `0x0101` |
| Device UDP port | `49151` |
| Device multicast group | `239.255.251.1` |
| Client response multicast group | `239.255.251.2`, on the request's source port |
| Multi-byte fields | Network byte order (big endian) |

Reference: ADAR sections 3 to 5.1, printed pages 2 to 6. Request fields continue across pages 4 and 5; verify both before implementing. The page 5 PDF table was visually checked during planning.

The document calls for multicast discovery cycles followed by limited broadcast cycles excluding known MACs. Implement bounded cycles with visible timeout/truncation. Join the response multicast group on the chosen interface, validate lengths and JSON before accepting candidates, and deduplicate by MAC. Discovery must not send Set Network Parameters, recovery or firmware-upload messages.

The default project scope is the local selected LAN. Discovery across VLANs depends on routing and multicast policy; manual address entry is required as an alternative. Finding a device does not authorise adopting it or operating its outputs.

The panel must respond to valid Discovery Requests using the unchanged schema and its own allocated family/OEM identity. It must respect request filters, MAC ranges and exclusions, and advertise active runtime network values. Consuming PixLite's API is not grounds to advertise that API as a panel service. See [ADAR responder and Assistant compatibility](ADAR-RESPONDER.md) for the response contract and evidence limits. ADAR network-setting and firmware/recovery services remain outside this discovery-only scope.

## PixLite transport and capabilities

Start with unauthenticated `GET /ver`, negotiate the highest mutually implemented API v1 minor version in the reported range, and gate each feature by supported version and permissions. The document describes versions through v1.9; do not assume every installed controller supports every feature. Unknown major versions are unsupported until reviewed.

HTTP/1.1 uses port 80; the reference specifies HTTPS on port 4443. Versioned request messages use the API root with JSON bodies. Use the exact request envelope and authentication from sections 3, 4 and 6. Operator username `oper` should be explicit because the documented default is `admin`. Do not send Administrator credentials for routine operation.

HTTP 200 is insufficient evidence that a request body succeeded. Parse protocol errors, response identity and result shape. Preserve Unknown after ambiguous transport completion; do not replay uncertain writes. Authentication uses a password-derived hash, which must never appear in diagnostics or backups.

The installed workspace offers Verify controller for a saved MAC. The firmware uses the saved Ethernet address, verifies TLS on port 4443, and reads `/ver` for family, API version and available Operator flags. It then sends an Operator `constantRead` for `dev.macAddr` and `dev.prodFamily`, requiring the expected response ID, family and saved MAC. The optional Operator password is used for that check by default. On playback-enabled firmware, administrators can explicitly enable touchscreen credentials during verification. After a successful authenticated identity check the panel keeps the reusable API credential in RAM, scoped to the saved MAC and address, profile revision and administrator generation. It expires after 15 minutes and is cleared by reboot, any saved profile change or administrator passcode rotation. The credential is excluded from browser responses, saved settings and backups. See Advatek PixLite Mk3 API v1.9, section 4, 17 June 2026.

After identity verification, the same TLS connection reads `fileList` with the two patterns in section 7.9.5. The panel accepts at most 64 KiB and 128 entries, preserves exact names and shows hidden files as hidden. A confirmed empty list is distinct from a missing card, busy controller, protocol refusal or unavailable catalogue. If the controller closes the verified connection, the panel reports the catalogue unavailable. The read never changes a cue mapping or deletes a saved file reference.

After receiving the full HTTP response to the catalogue request, the panel uses `statusRead` on that connection and accepts up to 16 KiB. The workspace labels the result Last read. The selected playlist comes from `status.params.file` and its current file item, when supplied, comes from `status.state.file`. Pause and playback errors come from `status.state`. If the status read fails, the earlier catalogue can still be displayed and the status is unavailable. A snapshot is neither a playback acknowledgement nor a measurement of optical output.

This path requires a locally approved CA, certificate date checking, a valid panel clock and a certificate name matching the saved address. The normal bench build has no controller CA and refuses the request without contacting the controller. In a trust-enabled build, an authenticated administrator explicitly sets the clock in Network from a computer whose date and time they have checked. The action is available once per boot and cannot set an earlier time than the panel currently holds. Qualify clock provisioning and certificate identity on the isolated bench. The JSON identity fixtures do not qualify TLS or live Operator permissions.

Direct output actions require the explicit `ADVATEK_PIXLITE_PLAYBACK` build option. The installed workspace confirms one saved controller and the requested action. File playback also confirms one visible file and its repeat setting. The confirmation expires after 30 seconds. On dispatch the panel repeats identity and status reads, checks the saved profile revision again and sends one write on the same connection. File playback also refreshes the catalogue and requires an exact visible filename match. Blank sends indefinite `modePlayback` with `op: Blank` and `durMs: 0`. Return to Live sends `modeLive`. Both can run without a media card, starting from Live or Playback mode. A correlated acknowledgement and a subsequent `statusRead` must both support the action before the UI reports verified readback. Rejection, unknown write outcome and acceptance without matching readback are separate results. The panel never resends an uncertain write.

Bound native cues use the same file playback path. A touchscreen confirmation captures one saved controller, exact filename and repeat setting for up to 30 seconds. Profile changes, passcode rotation, idle wake and navigation dismiss an outstanding prompt. After confirmation, the worker has at most 10 seconds to start the write within the original window, with revision, authority and any credential expiry checked again immediately before the write. Native playback can use a password-free Operator role or a currently enabled touchscreen credential. Web and native controller requests share one in-flight slot. Synthetic tests exercise confirmation, credential expiry and protocol separately. Bench TLS, playback and optical output still require verification.

## Planned action mapping

| User action | API concept | Reference |
| --- | --- | --- |
| List scenes and playlists | `fileList`, patterns `*.scn` and `*.pl` | Section 7.9.5, pages 86 to 88 |
| Play scene/playlist | `modePlayback`, `op: File`, exact filename; `cnt: 1` once or `cnt: 0` infinite | Section 7.7.3, pages 78 to 80 |
| Blank outputs | `modePlayback`, `op: Blank` | Section 7.7.3 |
| Return to Live | `modeLive` | Section 7.7.1 |
| Set intensity | `progInt`, `Pix` or supported `Aux:N`, factor `fc` 0 to 255 | Section 7.11, page 97 |
| Release intensity override | `progInt` priority/release semantics, verified against reference and fixtures | Section 7.11 |
| Refresh state | `statusRead` | Sections 7.14.1 and 7.14.2 |

Playback filenames are root-directory UTF-8 names of at most 63 octets. Keep media bindings per target and preserve exact case/bytes; display labels are separate. `fileList` can fail when there is no card, formatting is active or recording is in progress. Show these as distinct conditions where the response permits.

The API has one active mode/playback context per controller. Independent PixLites can run independent media. A group cue is a local fan-out policy, not a PixLite transaction or synchronised-start API.

The panel transport rounds `percent * 255 / 100` after range validation. Apply sends `HiSet` with the factor and zero duration. Release sends `Lo` without a factor or duration, leaving the programmed factor unchanged. The wired HTTPS path verifies identity and reads `status.outInt` before sending. Only an output reported in that read can be selected. A correlated acknowledgement has no result object. A second `outInt` read must confirm the selected output and the unchanged programmed factors and priorities of the other outputs. Live factors may change independently. An incomplete acknowledgement after a write is an unknown outcome and is never retried automatically. The native intensity screen uses this path after an explicit physical-touch confirmation. Transport and touchscreen host fixtures cover the workflow. Physical verification remains pending.

No media upload/delete/format, recording, configuration write or test pattern is required for the first release. The requested admin restart maintenance action is now in scope, with explicit confirmation and no replay. Its current browser implementation is simulated. See [diagnostics](DIAGNOSTICS.md).
