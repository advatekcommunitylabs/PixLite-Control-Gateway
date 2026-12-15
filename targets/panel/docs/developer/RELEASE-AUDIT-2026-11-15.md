# Release audit and Identify successor

Status: private. Candidate 92 is held before flashing for a startup storage
side effect. Release 93 corrects it and is installed over USB. Release 84 is
retained in the other application slot. Physical UI acceptance, live network
checks and publication gates remain open.

## Implemented

- Identify uses the approved white Advatek wordmark, neutral charcoal planes,
  a prominent device name, model identifier and a travelling diagonal accent.
  It replaces candidate 91's sonar geometry. The global accent controls the
  light and progress line. The eight-second lifetime, pointer consumption,
  sleep restoration and response-delivery admission remain unchanged.
- A repeated host-preview request reports Busy without replacing the animated
  surface. Countdown text updates in place on the existing shared timer.
  Orange/blue regressions verify the same DOM surface remains connected, the
  effect ends normally and no API request is sent.
- The visual reference is the user-supplied
  [Advatek consolidation site](https://product-consolidate--advatek.netlify.app/),
  inspected on 14 November 2026. Its composition informs the design; no font,
  product image or private site source was copied. Native text retains the
  licensed Montserrat fallback.
- Removed the unused native `open_media` callback. No controller protocol,
  public API or profile schema change is included in this successor.
- Removed browser verification text that asserted HTTPS even when the current
  transport is HTTP. Progress and success now describe identity/API validation
  without claiming an encrypted connection. English, French and Spanish agree.
- Added a complete installed-interface fixture runner to `npm run test:all`.
  It builds into a fresh private directory, sets both installed asset variables,
  clears partial-run filters and records source digests before and after.
  Browser fixtures run sequentially and intercept device traffic.
- Packaging now accepts a private validation output through
  `ADVATEK_BUILD_DIR`. Source paths, sibling checkouts and junction outputs
  are rejected before cleaning the generated package.
- `npm run release:check` checks the current source/content binding and hashed
  evidence references in `docs/release-gates.json`. Pending hardware evidence
  blocks publication. The command checks records, not the truth of physical
  claims, and cannot publish, sign or flash.

## ADAR diagnosis

The device responder binds UDP 49151. The discovery client binds an ephemeral
port and receives replies on that socket. The responder answers requests; it
does not continuously broadcast advertisements. Scanner results exclude the
panel's own Ethernet MAC, including A4-S compatibility mode.

A new held-socket regression runs the actual listener opener, scanner and reply
encoder against one port broker. Eight scans retain the listener, accept another
client's request while scanning, reject the panel's own advertisement and clean
up only the client socket after bind/receive failures. It sends no OS packets and
does not establish RTOS scheduling, Ethernet delivery or Assistant visibility.

The versioned Advatek ADAR v1.0 reference (22 October 2021), section 3, specifies
device port 49151, dynamic client ports and replies to the request source port.
No production socket change is justified by the source audit. Physical dual-role
discovery and API catalogue reads remain required.

## Offline evidence and limits

The full current aggregate suite passed. Current native LVGL tests pass in
the unchanged 96 KiB pool, including Identify over the maximum catalogue and
power-monitoring fixture. Orange/blue native frames and browser previews are
retained locally. Preview tests pass with no API requests or page errors.
Current Node tests pass 113 cases; protocol/storage fixtures pass, including
the new dual-role ADAR case. Candidate 92 builds with ESP-IDF 5.5.1 and the
pinned supplier profile. All 84 application overlay files match the SDK inputs.
Its unsigned app is 1,769,472 bytes; the private bench-signed app is 1,773,568
bytes in the existing 5 MiB slot. Signing/preflight fixtures reject wrong keys,
corruption, truncation, incompatible boards, profiles and storage layouts.
The linked SNTP override is strong. The only compiler warning is the existing
vendor touch API deprecation; no vendor source is changed to suppress it.

The installed package is 427,063 raw bytes and 130,976 stored bytes including
its manifest, within the unchanged limits. The browser and firmware packages
share the same verified manifest. The clean aggregate passed after updating
the stale fixtures described below.

The dependency audit reported zero known vulnerabilities in 53 build/development
dependencies. This is a registry snapshot, not proof of general security.
The current source inventory found no private Windows paths or token patterns.
PEM header matches are validator/header-only test strings. Reachable Git history
and all release artifacts still require the separate public-content gate.
An additional pattern screen of 2,511 blobs across reachable local Git refs
found no complete private keys, GitHub tokens or private Windows user paths.
This does not replace a semantic secret, provenance or licensing review.

The first installed matrix exposed three fixtures that ignored the private
installed asset directory. They now use the standard asset variables. Login
fixtures wait for an enabled input, and commissioning waits for the new-revision
catalogue read before reload, using semantic selectors that survive installed
identifier compaction. Failed diagnostic runs and process-stop records are
retained and are not counted as a passing matrix.

A standalone caught-fetch/reload reproduction triggers WebKit's access-control
page error on the synthetic `.invalid` hostname and does not trigger it on
loopback. Installed fixtures now share an intercepted loopback origin; the
numeric network-change fixture retains its two explicit test addresses.
No browser error assertions are filtered or weakened.

The initial full installed run passed 18 of 23 programs. Five older fixtures
needed current semantics: three media rows and per-row actions, leading MAC
suffixes for duplicate names, settings-only addresses, automatic catalogue
reads and repeatable clock updates. Assertions now cover those behaviours
explicitly while retaining zero output. The five corrected programs pass
separately. The aggregate diagnostic result remains failed, including its
source-change guard, rather than being relabelled as a clean run.

## Complete offline matrix

The clean aggregate passed 113 Node tests, normal/reduced browser and real-pointer
checks in three engines, 4,752 responsive layouts, guide checks and all 23
installed-interface programs. The installed runner recorded unchanged source
before and after. Failed diagnostic runs remain retained as failures.

A fresh host build also passed Identify DOM stability and expiry after the final
countdown correction. Embedded assets retain manifest digest
`564be714d588d3b5ec057932c7ca69261cec2b8b6cded29d7f395d137f38d502`.

## Startup storage hold found before flashing

The pinned ESP-IDF 5.5.1 NVS implementation writes namespace metadata when a
missing namespace is opened with `NVS_READWRITE`. Candidate 92's logo and
services initialization used that mode. Fresh USB-only snapshots confirm that
both namespaces are absent on this unit. No candidate 92 flash write occurred.

Candidate 93 loads these stores read-only and treats absent namespaces or blobs
as in-memory defaults. Only an explicit admitted Save opens a write handle.
Read and write handles close on success and failure. Failed or uncertain saves
retain the existing quarantine. Actual-source storage fixtures model namespace
creation separately from blob writes and pass missing/empty namespace boot,
read/write-open failures, handle closure, persistence and write/readback faults.

Release 93 builds with all 84 overlay inputs matched to the current source.
The unsigned app is 1,769,472 bytes and the bench-signed app is 1,773,568 bytes.
Current native LVGL and compiled-image protocol/storage suites pass, as do
wrong-key, corruption, truncation, board, schema and release signing fixtures.
Its web assets are identical to the clean 23-program installed matrix above.
The final host Identify countdown has its separate passing fresh-build check.
No repeat of the unchanged browser matrix is counted as new evidence.

The first repeated native command failed to open its artifact path because the
new output directory had not been created. That log is retained. Creating the
directory, without changing source, allowed the complete native suite to pass.

## USB installation and readback

The user confirmed USB-only isolation. Fresh hardware checks matched the retained
unit, chip revision, flash capacity, security state, partition table and identity.
The update wrote only the inactive app and its 4 KiB selection page. Separate
readback confirmed the signed release, valid-image state, unchanged NVS and
profile storage, retained identity/bootloader, storage partition and release 84
fallback. Two boots initialized the frame, pointer input and web server without
a startup fault. The verification invocation performed no flash write.

The source-backed namespace fix is now also supported by unchanged configuration
bytes after the first boot. Neither boot log establishes physical LCD appearance,
touch smoothness, network discovery or controller readback. Those checks remain
separate. No credential, profile, factory reset or controller output change was
performed. The browser installer remains disabled, and recovery of release 93
has not yet been exercised on the physical panel.

## Hardware and installation gates

Do not enable the browser installer merely because a firmware build passes.
The guide's model-specific card stays disabled until exact-board detection,
per-unit identity provisioning, backup, update and restoration are demonstrated.
The Contact Trigger flash map is not this panel's installation contract.

Before USB installation, bind the exact signed image, chip/MAC, current boot
slot, partition map, security flags and retained identity/settings. Preserve
the current working slot and verify all bytes outside the intended writes.
Do not weaken the profile compatibility ceiling: a newer app with an older
fallback can legitimately refuse newer profile fields until both slots support
them. Test that boundary before accepting accent/language persistence.

Installed web setup, actual ADAR coexistence, current controller HTTP readback,
recovery, A4-S/E16-S playback/restoration and LCD acceptance remain open.
No flashing, controller access, push or public visibility change is part of
the offline evidence above.
