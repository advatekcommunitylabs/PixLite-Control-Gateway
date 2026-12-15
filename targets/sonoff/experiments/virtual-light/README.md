# Zigbee virtual light probe

This bench project exposes the Dongle-M as one standard Zigbee dimmable light. IKEA DIRIGERA and the IKEA Home smart app are the first hub and app under test. The MG24 joins a hub as a router. Its standard servers handle On, Off and brightness on the radio. Its UART logs unicast and multicast commands delivered to the light, including the group and scene IDs in a decoded Recall Scene command. Learn mode and the gateway's existing coordinator profile use a separate build.

## Two independent checks

- **Hub recognition.** Look for one dimmable light in the hub app and record the display name it chooses. The Zigbee Basic cluster reports **Pixlite gateway** as the model and **Advatek Community Labs** as the manufacturer. The hub may use its own display name. Verify that On, Off and two distinct brightness values reach the radio. Compare the hub state and UART commands at each step, including after a power cycle.
- **PixLite control.** A later gateway build maps On and Off to configured cues and sends brightness to the existing live intensity path. Check the selected controller outputs independently of the hub state. Only report a controller change as confirmed after a PixLite readback. Boot, network rejoin, attribute reads and failed operations must leave the controller output alone.

The local DIRIGERA API can corroborate recognition and light state. The bench hub returned API `1.3.48` on firmware `2.685.0`. After an Action button press authorised API access, the inventory contained the hub alone. In IKEA Home smart, **Add device** opens Zigbee pairing. IKEA's firmware records distinguish Matter Bridge in `2.685.000` from the Matter Controller beta introduced in `2.805.006`. [IKEA firmware history](https://gpl-code.ikea.com/product/8) · [DIRIGERA API client and authorisation](https://github.com/lpgera/dirigera#authentication)

## Prepare the source

Use [Simplicity SDK 2025.6.3](https://github.com/SiliconLabs/simplicity_sdk/releases/tag/v2025.6.3), ZAP 2025.6.9 and ARM GNU 12.2.Rel1. From the repository root, stage the project into a new build directory.

```powershell
python targets/sonoff/experiments/virtual-light/stage.py <sdk-path> .build/virtual-light-probe
slc generate .build/virtual-light-probe/pixlite_virtual_light_probe.slcp --sdk <sdk-path> --with EFR32MG24A420F1536IM48 -np -d .build/virtual-light-build -o cmake
Set-Location .build/virtual-light-build/cmake_gcc
cmake --workflow --preset project
```

For a standalone SLC install, pass the Python and ZAP adapter pack directories with `--tool-path`. Use `ARM_GCC_DIR` and `NINJA_EXE_PATH` if SLT does not manage those tools. [Silicon Labs project generation guide](https://docs.silabs.com/simplicity-slc/6.0.15/slc-user-guide/project-generation-examples)

The script derives endpoint 1 from Silicon Labs' Z3Light sample. The generated descriptor uses the Home Automation profile `0x0104` and Dimmable Light device type `0x0101`, with Basic, Identify, Groups, Scenes, On/Off and Level Control servers. Zigbee Scenes here are the standard light cluster. SHOWTime cue selection will live in the gateway configuration.

Use the exact `EFR32MG24A420F1536IM48` target. The radio UART uses EUSART1, PC1 TX and PC2 RX at 115200, without hardware flow control. The ESP32 routes GPIO13 and GPIO17 to that radio. The radio-side pin assignment comes from the upstream router builder recommended by SONOFF and needs confirmation on the bench revision. [SONOFF hardware specification](https://dongle.sonoff.tech/guide/dongle-m/hardware-specification-dongle-m/) · [SONOFF GPIO and radio firmware guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/) · [Pinned router board manifest](https://github.com/Nerivec/silabs-firmware-builder/blob/68c3126c346a759089b0357a3f0d2a7c5954da6d/manifests/sonoff/sonoff_dongle-m_zigbee_router.yaml)

Simplicity Commander built and unpacked an application-only GBL. The unpacked 264,552 bytes of the build used for pairing matched the linked S-record. The later scene trace build also passed the byte comparison and adds 184 application bytes. Its capture still needs a live run.

## Before a live radio test

Use a spare Dongle-M or verify recovery of the existing unit's ESP32 image, MG24 coordinator firmware and Zigbee network state. Switching role can affect the coordinator's paired remotes. The existing gateway firmware owns the MG24 serial link. The standalone probe needs a local serial bridge through the ESP32 for the Network Steering command and traffic logs. The shared installer stays gated.

The 12 December bench check rediscovered DIRIGERA after reconnecting Ethernet. The hub reported firmware `2.685.0` and API `1.3.48`. Its inventory required the physical Action button. Following approval, it listed one gateway and zero lights. This is the baseline for the virtual light recognition test.

The Dongle-M then booted the probe. Its Basic cluster readback confirmed **Advatek Community Labs** and **Pixlite gateway**. With IKEA Home smart searching for a light, the radio joined on channel 25 and reported Network Steering success. The app discovered the light as **Light 1**. For a customer-facing setup guide, show where to name the light in the hub app and suggest **Pixlite gateway**.

The radio received the hub's On, Off and Move to Level commands. Its Current Level attribute read back two distinct values, `0x65` and `0xBC`, corresponding to about 40% and 74%. Hub control after a power cycle and PixLite cue execution remain pending.

## SHOWTime cues from hub scenes

First, create two scenes in IKEA Home smart for the same virtual light. Run both scenes and run each one twice. Observe unicast and group commands arriving at the radio. If DIRIGERA sends a different standard Zigbee Recall Scene group and scene ID for each one, the gateway can learn each ID and link it to a named cue while keeping one light in the hub. [IKEA Home smart scenes](https://www.ikea.com/se/en/customer-service/knowledge/articles/c5ec016d-cc0c-45b9-94f3-9b5e35feed2c.html) · [Zigbee Scenes commands](https://docs.silabs.com/zigbee/8.2.0/zigbee-af-api/scenes)

For an automated bench run, the community DIRIGERA client exposes local methods to create, read, trigger and delete scenes after Action-button approval. Run the same two scenes from the app and through the API, and compare the Zigbee traffic before treating those paths as equivalent. While the Dongle-M is in coordinator mode, temporary scenes with no actions can check the API alone. [DIRIGERA client scene methods](https://github.com/lpgera/dirigera#scenes)

If the hub sends On/Off and brightness only, use a virtual light per controller. Each light can have its own configured On and Off actions. An IKEA scene can operate several virtual lights together. Verify that intentional repeated activations work and that a reconnect or duplicate Zigbee packet cannot replay a cue.

### One virtual light for each PixLite

Let the installer select which PixLites to expose, then give each a name such as **Lobby** or **Façade**. Associate each Zigbee endpoint with the verified MAC of its assigned PixLite and keep the endpoint ID stable when the displayed list changes. Bind On and Off to that PixLite's configured SHOWTime actions, and use the slider for that PixLite's intensity. The hub can group the lights or run a scene across them. If the hub assigns generic names, match them to the gateway's names during commissioning.

Stage the bench probe with `--lights 2` to expose two Zigbee dimmable-light endpoints on one radio. This probe uses Network Steering and leaves legacy Touchlink commissioning disabled. Try On, Off and a different brightness on each light in the app. The radio log identifies the destination endpoint. Verify the separate On/Off and Current Level attributes by USB or UART after each command and again after a rejoin. The mapping from each endpoint to a real PixLite is a separate integration check. [Silicon Labs guide to Zigbee endpoints](https://docs.silabs.com/zigbee/9.1.2/zigbee-cluster-configurator-users-guide/04-adding-endpoints)

The pinned vendor coordinator recovery image is `donglem_mg24_zigbee_stable_1.0.0_115200_7.4.5.gbl`. Its SHA-256 is `44b81c1ecf81032b98d625388ae44c10d7c8a6abd1dcea10b2e2d934d7a311fa`. Simplicity Commander parsed both that image and the probe for the MG24 target. Verify the coordinator starts and check the original Zigbee pairings after recovering the radio. [Vendor firmware blob](https://github.com/iHost-Open-Source-Project/hassio-ihost-sonoff-dongle-flasher/blob/main/firmware-build/donglem_mg24_zigbee_stable_1.0.0_115200_7.4.5.gbl) · [SONOFF radio update guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/)

Evaluate whether the exact installed NCP supports host-controlled router joining and endpoint registration. It could reduce the firmware update to one processor. [Silicon Labs EZSP reference](https://docs.silabs.com/zigbee/latest/sisdk-ezsp-reference-guide/) · [EmberZNet router roles](https://docs.silabs.com/zigbee/latest/advanced-zigbee-programming-with-apis/02-introducing-the-emberznet-pro-api)

### Switching modes from the Gateway setup page

Keep the same **Zigbee mode** control in USB setup for both roles. **Pair Zigbee devices directly** uses the Dongle-M as coordinator. **Expose lights to a smart-home hub** joins the hub's network as a router. The browser selects a role from the gateway's advertised capabilities, sends one explicit request, and waits for an independent running-mode readback. Pending and recovery states suspend pairing and Learn controls. The current Gateway ESP32 firmware advertises only the coordinator role.

Prefer keeping the same qualified radio firmware and having the ESP32 own the role transition. The pinned Tasmota host currently forms a coordinator network and checks that role on startup. The EZSP API supports joining as a router and registering endpoints. Qualify those operations on the exact Dongle-M firmware before advertising a second role. [Silicon Labs networking frames](https://docs.silabs.com/zigbee/9.1.2/sisdk-ezsp-reference-guide/06-networking-frames)

Store the direct remote pairings and hub settings in separate private network contexts. Keep their cue mappings associated with the correct role and verify that counters remain valid when restoring a saved network. On the bench, switch direct to hub and back, interrupt power during a transition, and verify that the original E1743s and controller assignments recover without replaying a cue. Confirm that both virtual lights are visible and independently addressable on DIRIGERA. The SONOFF radio flasher and the same-unit backup remain the physical recovery path while this work is in qualification. [SONOFF radio management guide](https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/)
