# Installed Network editor candidate

The installed browser now edits the panel's automatic/static mode, IPv4 address, subnet mask, gateway and DNS. Field edits are local. Apply, Keep and Roll back are separate authenticated commands. A 202 response means submission, never a claim that settings were applied or saved. The user reads actual status for the outcome.

A fixed-size mailbox transfers value copies from the HTTP task to the existing native network owner. Its non-waiting atomic lock contains only bounded copies and state changes. No I/O or credential is stored under that lock. Preparation expires after five seconds, including body reads and the response boundary. A failed, late or canceled response cannot dispatch a command. The owner consumes a committed command once, acquires the existing network lease, and repeats credential-generation, current-profile revision, local activity and controller-address checks. Native and browser edits do not create separate trial controllers.

The native trial keeps its original 120-second monotonic anchor. Keep checks authorization, current revision and active interface before the existing credential-guarded NVS transaction. Restoration and uncertain-write handling retain the previous core's rules. No display, controller output, credential change, firmware upload or cue-profile write is authorized by a network token. Other mutations still require the same exclusive lease. A browser command cannot keep a native-owned trial.

The status read includes the current saved-profile revision. This lets a fresh network read bind an independent network transaction without replacing an unsaved cue draft when another client changed the profile. Changing that revision during a read or trial refuses the stale operation. A different credential generation cannot read an old active token. Once that old operation is terminal, a new administrator sees an idle service without inheriting its token.

After changing address, the browser offers a numeric HTTP link without credentials. The user checks the address on the touchscreen, opens it, signs in again and reads status. Keep requires the displayed active address and mode to match that origin and captured candidate, with a matching revision and time remaining. Countdown updates use the last server result and subtract request time; they do not extend the server deadline. Unknown command results block further mutation until a coherent fresh read. Invalidated credentials clear the browser session. No command is retried automatically.

Native networking remains available during browser trials for status and rollback. Its Keep control is disabled for a browser-owned trial. Closing local Admin does not invalidate the separate browser owner. Pending static restoration continues to hold the network lease until actual readback.

The firmware still defaults to HTTP on port 80. Wi-Fi and Bluetooth remain disabled. The profile schema, NET v2 record and storage contract 2 are unchanged. Two HTTP routes increase the configured URI capacity from 18 to 20 with the same 10 KiB stack and three sockets. Body parsing is limited to 512 bytes and depth two. The installed raw-asset growth guard increases from 400 to 416 KiB for this feature; the 128 KiB gzip-plus-manifest limit is unchanged.

## Controller discovery

The panel's ADAR scanner is independent of its optional device responder. The scanner remains enabled for PixLite Mk3 controllers without assigning or impersonating a panel product identity. It uses the Ethernet interface, two multicast cycles, a final limited-broadcast cycle, and MAC exclusions, with at most sixteen returned controllers. This is a bounded discovery action, not an assertion that every ADAR product family is supported.

A new test of the actual scanner first failed because the fallback destination was the directed subnet broadcast. The production correction uses `255.255.255.255`, as specified by Advatek Lighting, *Advatek Discovery and Recovery Protocol V1.0*, V20211022 (22 October 2021), section 4. Held socket fixtures cover the actual request encoder, multicast membership, chosen Ethernet interface, fallback address, duplicate exclusion, source-address/identity validation, malformed replies, the device cap, an empty scan and socket failure closure. They open no OS sockets and qualify no physical network.

## Verification

The following checks passed on 5 November 2026:

- Strict TypeScript, 87 unit tests and all 907 messages in the three language catalogs.
- The native protocol runner, including the actual ADAR scanner and the compiled release-52 descriptor. HTTP fixtures reject foreign Host/Origin values, HTTPS and wrong ports, partial or late bodies, stale credentials/revisions, failed response sends and repeated command consumption.
- The full native LVGL host runner, including a browser-owned network trial through the actual worker, explicit Keep, one persisted save and no controller output.
- The installed network flow at 1440 px and 390 px in Chromium, Firefox and WebKit. Cases include reconnect in a new window, fresh sign-in, malformed status refusal, explicit Keep, unknown-result holds, preservation of an unsaved draft across another client's profile save, countdown expiry, explicit rollback and invalidated credentials.
- The comprehensive installed-workspace browser fixture, including controller discovery/adoption, profile save, previews, explicit output requests, update controls and backup restoration, all with intercepted synthetic responses.
- The ESP-IDF 5.5.1 native build and local RSA signing/preflight fixtures. The image uses HTTP with no HTTPS listener, Wi-Fi or Bluetooth component. Controller certificate verification remains enabled.

The earlier full offline suite passed 3,084 browser checks, 4,752 responsive layouts, 366 responsive interactions, 99 Simulator checks and 396 guide layouts with 24 guide flows. All twenty rebuilt offline web/device artifacts subsequently matched that tested set byte-for-byte. A later full-suite attempt was incomplete after Firefox reported out-of-memory and other browser processes hit resource errors. Its remaining exact disposable Chromium instance was stopped, the suite returned nonzero and its previews closed. That attempt is retained as a failure, not a second full pass.

The first final installed-network attempt passed both Chromium widths but timed out at a disabled Firefox startup sign-in field. The next run added failure-state capture only and passed all six contexts. No application guard or startup timeout was weakened. The first timeout is retained without attributing a cause that was not observed.

The installed package contains ten assets: 418,444 raw bytes and 127,002 stored bytes including its manifest. Host and intercepted-browser cases do not qualify a physical network migration or live ADAR discovery. The source-bound signing receipt and image hashes are private local evidence.

## Remaining acceptance

The candidate has not been flashed. Physical address changes, competing hosts, cable recovery, persistence through reboot and update, normal Assistant discovery with an allocated identity, signed OTA/rollback and wired recovery remain open. The installed hostname editor and network-backup import are not implemented. Final measured LCD calibration remains a separate release gate.
