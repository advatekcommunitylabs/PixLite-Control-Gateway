"""Stage a Zigbee dimmable-light probe using the local Simplicity SDK."""

import argparse
import json
from pathlib import Path
import shutil


def stage(sdk: Path, output: Path, light_count: int = 1) -> None:
    sample = sdk / "protocol/zigbee/app/projects/z3/zigbee_z3_light"
    descriptor = (sdk / "simplicity_sdk.slcs").read_text(encoding="utf-8")
    if 'sdk_version: "2025.6.3"' not in descriptor.splitlines():
        raise ValueError("Use Simplicity SDK 2025.6.3 for this probe.")

    profile = json.loads((sample / "config/zcl/zcl_config.zap").read_text(encoding="utf-8"))
    endpoint = next(item for item in profile["endpoints"] if item["endpointId"] == 1)
    light = profile["endpointTypes"][endpoint["endpointTypeIndex"]]
    if endpoint["profileId"] != 0x0104 or light["deviceTypeCode"] != 0x0101:
        raise ValueError("SDK endpoint 1 does not describe a Zigbee dimmable light.")

    # Retain the light's standard servers. The sample also has Touchlink,
    # Green Power, OTA and occupancy features that this probe does not need.
    servers = {0x0000, 0x0003, 0x0004, 0x0005, 0x0006, 0x0008}
    light["clusters"] = [
        cluster for cluster in light["clusters"]
        if cluster["side"] == "server" and cluster["code"] in servers
    ]
    if {cluster["code"] for cluster in light["clusters"]} != servers:
        raise ValueError("SDK dimmable-light servers have changed.")
    basic = next(cluster for cluster in light["clusters"] if cluster["code"] == 0)
    # Basic cluster attributes for manufacturer name, model identifier and mains power.
    identity = {4: "Advatek Community Labs", 5: "Pixlite gateway", 7: "0x01"}
    for attribute in basic["attributes"]:
        if attribute["code"] in identity:
            attribute["defaultValue"] = identity[attribute["code"]]
    endpoint["endpointTypeIndex"] = 0
    profile["endpoints"] = [
        {**endpoint, "endpointId": endpoint_id}
        for endpoint_id in range(1, light_count + 1)
    ]
    profile["endpointTypes"] = [light]

    config = output / "config/zcl"
    output.mkdir(parents=True)
    config.mkdir(parents=True)
    # Resolve the SDK paths explicitly because this file has moved out of the SDK.
    packages = {
        "zcl-properties": sdk / "app/zcl/zcl-zap.json",
        "gen-templates-json": sdk / "protocol/zigbee/app/framework/gen-template/gen-templates.json",
    }
    for package in profile["package"]:
        package["path"] = packages[package["type"]].as_posix()
        package["pathRelativity"] = "absolute"
    (config / "zcl_config.zap").write_text(json.dumps(profile, indent=2) + "\n", encoding="utf-8")
    shutil.copyfile(sample / "main.c", output / "main.c")
    here = Path(__file__).resolve().parent
    for filename in ("app.c", "pixlite_virtual_light_probe.slcp", "sl_iostream_eusart_vcom_config.h"):
        shutil.copyfile(here / filename, output / filename)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("output", type=Path, help="A new scratch directory for the staged probe.")
    parser.add_argument("--lights", type=int, choices=(1, 2), default=1, help="Number of virtual lights in the probe.")
    args = parser.parse_args()
    stage(args.sdk.resolve(strict=True), args.output.resolve(), args.lights)
