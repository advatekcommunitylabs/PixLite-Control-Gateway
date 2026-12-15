# Public Community beta readiness

The user requested a public Advatek Community Labs project and link when ready
on 14 November 2026. This authorizes eventual public repository visibility and
a **Community beta** listing. It does not claim completed hardware qualification
or waive the earlier A4-S/E16-S gates. The later request resumes audit and
preparation for an exact hardware installation and web setup check. It does not
waive recovery or authorize public visibility before the hardware gates pass.
No new automation is created for this milestone.

## Project identity

- Repository: [PixLite Mk3 Touch Panel](https://github.com/advatekcommunitylabs/PixLite-Mk3-Touch-Panel).
- Listing status: **Community beta** when published; **Community beta candidate** while private.
- Hardware: **Portworld YC-SM43P**, ESP32-S3, 4-inch, 480 x 480 touchscreen.
- Networking: Ethernet only. No Wi-Fi or Bluetooth setup/fallback.
- Support: Community project, not a supported Advatek product release.

## Current disposition

The repository is private. At the initial check, the local firmware branch was 45 commits ahead of its
GitHub branch. The default branch therefore must not be
presented as the latest tested firmware by changing visibility alone.

See the [current audit](RELEASE-AUDIT-2026-11-15.md) for the latest successor.
Earlier offline results do not satisfy the outstanding physical gates.
Release 93 is installed over USB with two successful boots and separate storage
readback; release 84 is retained as fallback. Live setup, discovery, recovery and
physical acceptance remain open. `npm run release:check` must refuse
publication while the bound records in `docs/release-gates.json` are pending.

## Required before public publication

| Gate | Current evidence / next action |
| --- | --- |
| Physical UI and current firmware | After offline acceptance and fresh target preflight, install the exact signed image; verify input, transitions, persistence and compatible recovery. |
| A4-S and E16-S | Complete the agreed scene/playlist dispatch, exact restoration, cleanup, independent stop and explicit release for both controllers. |
| Final LCD acceptance | Complete the agreed colour/brightness gate on the final hardware image. |
| Public installation story | Clearly identify supported hardware and provide the reviewed installation/recovery route, or explicitly limit the beta to the source/developer audience. Do not imply the proposed browser USB installer already exists. |
| Content and licensing | Review the exact publishable commits, reachable history and artifacts. Exclude credentials, keys, unit-specific identities, private captures, protocol PDFs and private source paths; retain required third-party notices. |
| Current-source release | Reconcile the exact accepted source and validation scope, then push through the agreed branch/main review process. Do not replace this with a visibility-only change or publish an unsigned bench image as a general installer. |
| Public readback | Verify default-branch SHA, README beta status, hardware model and PUBLIC visibility; then add the reviewed row to the current Labs profile and verify it without sign-in. |

## Prepared listing

> **PixLite Mk3 Touch Panel** | **Community beta** | Ethernet touchscreen controls
> and local web configuration for the **Portworld YC-SM43P** (ESP32-S3, 480 x 480).

A proposed Labs profile edit is retained outside tracked source under the
`.local/current-public-beta-readiness.txt` evidence pointer. Its current profile
SHA must be refreshed before writing. Preserve the existing Home Assistant,
Loxone and upstream integration entries and anchors. Do not publish the draft
row while its destination is private.

No public site, GitHub Actions, prerelease binary, visibility change, merge,
force-push or history rewrite is implied by this preparation.
