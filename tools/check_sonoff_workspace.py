#!/usr/bin/env python3
"""Read-only check of local build composition. Does not approve any release."""
import argparse
from pathlib import Path

from prepare_sonoff import workspace_assets
from package_sonoff_installer import APP_OFFSET, RECOVERY_MARKER


def check(directory: Path):
    recovery = (directory / "tasmota32-safeboot.bin").read_bytes()
    normal = (directory / "tasmota32.bin").read_bytes()
    factory = (directory / "tasmota32.factory.bin").read_bytes()
    page, policy = workspace_assets()
    if RECOVERY_MARKER not in recovery or not factory.startswith(recovery, 0x10000):
        raise ValueError("Rebuild normal firmware with this USB recovery image")
    if not factory.startswith(normal, APP_OFFSET):
        raise ValueError("The factory app differs from the normal image")
    # Use the same Python and zlib versions used to prepare this checkout.
    for marker in (page, policy.encode("ascii"), b"PixLiteWebResult", b"PixLiteWeb "):
        if marker in recovery or normal.count(marker) != 1 or factory.count(marker) != 1:
            raise ValueError("Expected the workspace and USB setup only in the normal app")
    print(f"Checked {len(page)} gzip bytes, script policy, USB commands and both factory app slots")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path, help="Tasmota build_output/firmware directory")
    check(parser.parse_args().firmware)
