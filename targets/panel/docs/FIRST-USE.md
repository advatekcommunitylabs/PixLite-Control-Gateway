# First connection and factory reset

Offline mock checkpoint, 23 October 2026. A fresh browser profile starts without saved PixLites, groups or cues. Existing saved profiles are preserved. Reset demo loads example controllers and cues; web Backup > Factory reset panel or local More > Admin settings > Backups & reset clears them after confirmation and returns to first-use setup. This is browser simulation, not device firmware reset.

Browser setup-code policy, 14 November 2026: once a controller is saved, the
browser preview hides the initial setup code and its reveal action, even if
the factory credential is still active. Use saved configuration, not the
current draft or controller connectivity, to decide this. First-use setup
retains its code guidance. This changes browser presentation only, not native
code retrieval, stored credentials or authentication.

Current commissioning policy, 12 November 2026: start with one empty cue page and no example cues. Saving the first controller does not create cues. Add playback cue creates only one draft cue after an explicit action; media selection and Save remain explicit. The installed editor no longer offers the built-in example-cue catalogue, and its pre-sign-in state is empty. Existing saved cues are preserved on upgrade, sign-in and ordinary saves. Simulator examples remain available only through explicit demo actions. The native factory profile already follows the empty-page policy. Candidate 76 contains the web-editor change and is not installed. See [commissioning validation](developer/VALIDATION-EMPTY-COMMISSIONING-2026-11-12.md).

Native firmware checkpoint, 12 November 2026: release 62 shows the actual Ethernet address and subnet mask in Setup. Its background remains the solid charcoal introduced in release 55. The current browser presentation below remains a separate mock. See [Setup and DHCP validation](developer/VALIDATION-SETUP-MASK-DHCP-2026-11-12.md) for physical verification and remaining limits.

After [startup preparation](STARTUP.md), when no controllers are saved, the fixed 480 x 480 panel shows the official Advatek logo and:

> Connect to http://[current IP address] to configure this device and connect to PixLite.

The setup presentation uses smaller regular-weight typography, a compact address card and the official white logo. Low-contrast charcoal planes drift on 24- and 32-second alternating CSS loops over a restrained accent glow. They are decorative, clipped behind the content and ignore touch input. Reduced-motion mode keeps the background static. The accent follows the configured palette; factory reset restores Advatek orange. No video, additional image or font file is bundled. The existing local font preference and system fallbacks remain subject to the [font licensing decision](BRAND-AND-ICONS.md). This browser effect is not a measured embedded rendering-performance result.

The numeric address comes from the active panel network view, including DHCP, AutoIP fallback and a confirmed static address. It is the panel address, not a PixLite address. All addresses shown by the mock are fixtures. On real firmware, display the acquired Ethernet address; while no usable address exists, show that the panel is waiting for Ethernet/address assignment rather than inventing one. Actual link/address acquisition remains unimplemented.

More exposes Network settings through the shared web/local admin passcode flow, generated on first use or factory reset. Changing, applying and keeping networking retain the existing authorization and rollback requirements. The unconfigured touchscreen keeps operator controls hidden. Tap **Find PixLites** on the setup screen and sign in with the panel's Admin code. The panel scans its wired network once the link is up. Select a result and tap **Add PixLite** to save it. This works before setting up the web interface. Tap **Scenes & playlists** after saving to browse the controller's media. Setup stays visible through idle time so the installation instruction is not replaced by a wake screen. Explicit wake/lock previews remain available through the web interface.

Use web PixLites > Find demo devices > Add to draft to assess adoption, then Save to panel. The saved touchscreen stays unconfigured until the first controller is saved. Draft preview can assess the proposed controller independently. The first controller can be saved before any cues are created. A failed or disconnected saved controller retains its configured operator interface and connection state; disconnection is not a factory reset. Controller discovery, adoption, save, import and page changes issue no output command.

Factory reset mock clears saved controllers, cues, groups, uploaded artwork, palette, both passcode verifiers and custom networking. It restores Advatek orange, automatic Ethernet and the default shared admin code 000000. The local route requires admin access, acknowledgement and confirmation within 30 seconds. Cancellation preserves the profile. Factory reset does not change external simulated PixLite playback or media. Wi-Fi and Bluetooth remain disabled. The mock's bundled device fixtures remain available only through explicit web discovery or Reset demo.

The [setup suite](../tests/mock-setup-evaluate.js) has 19 browser checks and its [reload suite](../tests/mock-setup-reload-evaluate.js) adds one. Run them only in a disposable context after clearing that context's mock storage key and reloading. Checks cover first boot, fixed layout, address changes, admin access, explicit save, draft isolation, disconnection, reset cancellation, reset and reload. One model test validates empty setup and backup migration without weakening dangling-reference checks. These are offline interaction checks, not physical commissioning evidence.
