# Responsive colour layouts, 12 November 2026

Release 82 fixes the preview/readiness coupling reported after the release 81 installation. The wheel, RGB level, presets and Fine tune remain usable for preview without a successful controller read. Apply and Return to Live retain their existing verified-layout, authority and confirmation requirements. Unknown layouts do not become healthy readback or permit output.

## Controller and group behavior

The native picker shows the channels from a verified RGB, RGBW or RGBWX layout. W and X are hidden when unsupported. Selecting a controller starts its existing bounded layout read; a previously verified channel count can immediately inform that controller's preview while the new read is pending. The installed web controls retain equivalent session-bound preview metadata. Cached metadata never enables Apply. Without any known layout, RGB preview remains available while the explanation and disabled Apply remain visible.

The installed group cue picker reads every selected member before enabling Use colour. It chooses the largest known channel set. Group execution projects the captured values into three, four or five channels according to each member's verified layout. RGB ignores W/X; RGBW uses W and ignores X. The model retains per-member layout snapshots to detect a changed head even when the group's maximum channel count stays the same.

If all five-channel members have explicit white assignments and no RGBW member is present, the picker uses Warm/Cool labels and maps their physical order individually. Other known combinations use generic White (W) and Extra (X) in physical channel order. No warm/cool role is inferred for a four-channel head. Unknown layouts block the entire group. A stored semantic Warm/Cool cue still refuses an unknown assignment or an incompatible four-channel member until it is recaptured.

Native group playback reads every member before the first write and captures each verified physical layout for the existing dispatch revalidation. Previewing, switching controllers, choosing channels and using a colour in a cue do not dispatch output. The saved profile schema, storage layout and public API are unchanged; the new per-member model snapshot is transient.

## Offline evidence

Private evidence is referenced by `.local/current-colour-layout82.txt`.

- Strict TypeScript, 1,269-message catalog checks and 98 Node tests passed, including all RGB/RGBW/RGBWX covering combinations and explicit/unassigned W/X combinations.
- All 15 actual native LVGL host scenarios passed with fake board/transport callbacks and the unchanged 96 KiB pool. New checks cover RGB/RGBW/RGBWX controls, offline preview, immediate cached target switching, fresh-read invalidation, RGB plus RGBW/RGBWX dispatch projection, semantic white order and all-member refusal before output.
- Installed Colour checks passed all three browser engines at 1440 and 390 pixels, including cached switching with Apply blocked. Group picker checks passed the same six combinations, reading all three fixture members and refusing malformed layouts without output.
- Installed intensity checks passed six combinations. The 12-layout panel preview matrix passed. Localization passed its configured/unconfigured, three-engine, two-width and three-language matrix.
- Current focused mock Colour and protection checks passed 15 evaluator records and 285 checks. These include actual simulated mixed-group Apply, generic W/X fallback and protected-value capture. They use disposable loopback previews.
- The broader offline run is retained separately. Its initial build predates the final per-member model guard and generic-white fallback; the current focused checks cover those later changes. It must not be described as a single monolithic final-source hardware pass.

The new preview behavior exposed a fixture assumption: the presence of an RGB slider or Apply button no longer proves a read has completed. The installed Colour test now waits for the read control to become enabled again. The sign-in fixture also waits for the startup editor to leave its inert state. Intermediate failed logs remain retained.

Unused mock-only scene/device CSS was excluded from the installed bundle without changing host styles or raising limits. The verified final package contains 428,878 raw bytes of 430,080 allowed, 125,007 gzip bytes and 128,293 stored bytes including the manifest of 131,072 allowed.

## Firmware and physical boundary

The separate ESP-IDF 5.5.1 release 82 build completed with the same effective configuration and partition map as release 81. All 56 SDK overlay inputs match the current source. Its regenerated embedded header is byte-identical to one generated independently from the final verified web package.

The signed 1,445,888-byte image passed the existing board, silicon-revision, release-order, profile-schema, storage-layout, signature and payload checks. SHA-256: `f2abfdb7cab34c8b7694d43b704b10546edcc588600e1a09eb15f59011cb7bc1`.

Live PixLite and ADAR checks remain prohibited while the controller tests hold their resources. No live controller behavior is established by these fake fixtures. Exact candidate 80 and the release 81 image remain preserved. GitHub push remains gated by the A4-S/E16-S checks and cleanup.

## USB installation

The standing panel-only USB authorization and the user's confirmed Ethernet isolation remained in force. Release 82 was installed into inactive `ota_1` at `0x520000`; only its signed application and the 4 KiB OTA selection page at `0x10000` were written. Fresh USB checks matched the known board, existing security state, release 81 active image, release 70 inactive image, retained identity, bootloader, partition map and prior OTA state before any write. Release 81 in `ota_0` and its valid OTA selection page were preserved as the fallback. Release 70 remains archived.

Installation completed normally in 79.313 seconds. The written application matched readback before the selection page was published. The first boot reported its display frame ready and pointer input registered, then accepted the trial image. A separate USB readback completed normally in 53.703 seconds without invoking another firmware write. OTA sequence 24 was valid, with valid sequence 23 retained as the release 81 fallback. A second boot passed the same startup checks. Both commands returned exit 0 and closed their serial handles.

NVS and saved-profile bytes remained identical after boot. Retained identity, bootloader, partition table and storage checks passed. The panel still reports profile revision 14 and 90% brightness. The install did not erase, reprovision or migrate those settings. No eFuse operation, full flash, uncertain retry, PixLite request or ADAR request occurred.

Private USB results, original retained bytes, source helper, boot logs and aggregate hashes are referenced by `.local/current-usb-colour82.txt`. `.local/current-panel-installed.txt` references the installed-state record. The user has been asked to drag the physical wheel and RGB level with Ethernet still disconnected. Physical picker acceptance is pending that feedback; pointer registration alone is not a measured touch response.

The broader offline run also completed: 153 evaluator records with 3,132 checks, 4,752 responsive layouts, 99 Simulator layouts, 366 responsive interactions and 396 guide layouts with 24 guide flows. Its earlier-source boundary above still applies. The existing guide report marks a WebKit screenshot-only CSP bypass, not a production CSP qualification. Current focused checks cover the final mixed-head policy changes. Nothing was pushed to GitHub.
