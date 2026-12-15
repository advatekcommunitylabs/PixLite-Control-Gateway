# Mock-device creation and release removal

25 October 2026. This describes the offline host review build, not panel firmware.

## Create a fixture in Simulator

1. Build with `npm run build`, start `npm run preview`, and open **Simulator** from the header.
2. Find **Add an example PixLite**, select an available controller model, enter a display name and a valid, unique IPv4 address, and choose **Create virtual controller**.
3. Open **Device interface** and sign in using the shared admin code shown on the unlocked panel preview.
4. In **PixLites**, choose **Find controllers**, then **Add to draft** for that fixture. **Connect by IP** also works with its configured fixture address.
5. Choose **Save changes** to adopt it. Creation, discovery, adoption and Save do not send any lighting action.

There are three fixed fixture profiles, A4-S Mk3, E16-S Mk3 and A16-S Mk3, with one virtual instance per profile. Editable names cannot change power, fuse or pixel capabilities. If every profile already exists, creation is disabled with an explanation. Open the separate Simulator and remove an unused virtual device to create that profile again. Removing a virtual device simulates its absence; it does not remove an already saved panel assignment.

The creator is available only in **Simulator**. That tab also owns disconnects, microSD, Aux direction, color layout, monitoring conditions, file deletion, command/update outcomes, engineering notes and activity logs. Keep both tabs on the same origin, including hostname and port. These are local in-memory fixtures with browser persistence for fixture identities. No device or host network interface is contacted.

## Source locations

- `mock/virtual-creator.ts` contains the Simulator-only creator.
- `mock/app.ts` requires both `__HOST_PREVIEW__` and the Simulator surface for fixture mutations and update health choices. Controller adoption remains a separate device-interface action.
- `mock/simulator.ts` renders the creator, fault controls, update health choices, engineering notes and activity log. It preserves creator form edits across renders.
- `mock/preview-bridge.ts` coordinates these host preview tabs. It is not a transport or authentication boundary.
- `tools/package-web-assets.mts` rejects leaked creator modules, markers and actions in the device package.

The creator and Simulator carry explicit `RELEASE` comments. The device build excludes the creator, Simulator and coordination code. Its remaining controller behavior is still a mock. The host SPA does not import the creator module; injecting a fixture action into that surface cannot invoke its handlers.

## Before an actual release

Keep the host-only creator, Simulator entry, navigation links, fixture handlers, snapshot hooks and preview bridge outside the release source/entry path. If retained as contributor tooling, use an explicit development target that cannot be included in release artifacts.

Replace in-memory discovery, fixed identities and simulated playback/telemetry with a qualified adapter and production authentication. Do not simply rename mock controls or hide the ribbon. Preserve scene visibility, protected-action policy, complete-list reconciliation, no-replay behaviour and separate network Apply/rollback.

Run the build and package verifier. Inspect the release manifest and JavaScript for `virtual-creator`, `data-mock-creator`, `virtual-create`, Simulator links, snapshot APIs and BroadcastChannel coordination. Verify that PixLites offers only real discovery and manual connection. Retain the device build exclusion test and browser coverage for both creation and explicit adoption while the mock exists.

Actual firmware release also requires the hardware, transport, storage, authentication and recovery gates in [validation](VALIDATION.md). Passing a browser build or deleting a creator is not hardware qualification.
