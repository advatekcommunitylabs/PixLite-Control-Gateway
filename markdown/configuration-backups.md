# Configuration backup format

A backup is a UTF-8 JSON file with a shared header and settings for the named board. The header lets someone check the hardware immediately. The settings retain the layout, input and action types that each device actually supports.

```json
{
  "format": "pixlite-gateway-config",
  "version": 1,
  "device": { "boardId": "sonoff-dongle-m-mg24" },
  "settings": {
    "siteTimeServer": "time.site.example",
    "cues": {
      "pixlite": { "ipv4": "192.0.2.42", "mac": "001122334455" },
      "osc": { "sender": "192.0.2.5", "port": 9000 },
      "zigbee": {
        "devices": [
          {
            "ieeeAddress": "00124B0001234567",
            "name": "Lobby switch",
            "states": [
              {
                "name": "On",
                "event": { "endpoint": 1, "cluster": 6, "command": 1, "mode": 0 },
                "action": { "kind": "file", "file": "Welcome.scn", "loop": false }
              }
            ]
          }
        ]
      },
      "actions": { "single": { "kind": "live" } }
    },
    "assistantTags": { "shared": false, "tags": [{ "name": "Lobby", "type": "Zone" }] }
  }
}
```

Here the named Zigbee state plays `Welcome.scn`. The separate `single` action returns the controller to Live when the configured OSC sender sends `/pixlite/cue/single`. The file retains the exact filename and event fields used by the firmware.

| `device.boardId` | Settings included | Restore behaviour |
| --- | --- | --- |
| `portworld-yc-sm43p-395hsd` | Controller names, cue pages, playback bindings, display and wake settings. Newer profiles can include additional display preferences and groups. | Review in a draft, then save. Use the current destination revision. |
| `waveshare-esp32-s3-eth` | Saved PixLites, contact names, actions, GPIO assignments, network addressing and LED settings. | Use the matching board. Check static addresses before reusing a backup on a network with the original unit still attached. |
| `waveshare-esp32-s3-eth-8di-8ro` | The same Contact Trigger settings with its own isolated input assignments. | Use the matching board. Its input terminals have their own pin map. |
| `sonoff-dongle-m-mg24` | PixLite target, OSC input, Zigbee device names and mapped states, site time and supported Assistant tags. | Load as a draft. Save cues, time and tags using the respective controls. Pair the original Zigbee devices on a replacement unit. |

The `version` field describes the shared header. A device can retain its own `settings.schemaVersion` for migrations. Each importer checks the exact board and validates its own settings. Existing Touch Panel and Contact Trigger files remain accepted by their respective interfaces. A new board can use the shared header with its own settings and validator.

Configuration files omit passwords, access tokens, pairing keys, firmware images and live controller state. They may contain site addresses, hardware identities and cue names, so store them with the installation records. Save PixLite media and any artwork separately. See the [device backup steps](getting-started.md#back-up-a-configured-device).
