"""Read-only USB intake for a factory Portworld YC-SM43P."""
import argparse
import hashlib
import json
import os
from pathlib import Path

BOARD = "YC-SM43P/395HSD"
FLASH_SIZE = 16 * 1024 * 1024
ESPTOOL_VERSION = "5.3.1"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def capture(esptool, cmds, port):
    if esptool.__version__ != ESPTOOL_VERSION:
        raise ValueError(f"Use esptool {ESPTOOL_VERSION}.")
    with esptool.detect_chip(port=port, connect_attempts=3) as chip:
        if chip.CHIP_NAME != "ESP32-S3":
            raise ValueError("This is not an ESP32-S3.")
        security = chip.get_security_info()
        flags = security["parsed_flags"]
        if (security["chip_id"] != 9 or flags["SECURE_BOOT_EN"] or
                flags["SECURE_DOWNLOAD_ENABLE"] or flags["DIS_USB"] or chip.secure_download_mode or
                chip.get_secure_boot_enabled() or chip.get_flash_encryption_enabled()):
            raise ValueError("This panel's security configuration does not support this backup.")
        mac = chip.read_mac()
        if mac is None or len(mac) != 6 or not any(mac) or mac[0] & 1:
            raise ValueError("Could not establish the chip identity.")
        revision = chip.get_chip_revision()
        stub = cmds.run_stub(chip)
        if not stub.IS_STUB or cmds.detect_flash_size(stub) != "16MB":
            raise ValueError("This panel does not report 16 MiB of readable flash.")
        stub.change_baud(460800)
        print("Reading the flash twice for verification. Leave USB and power connected.", flush=True)
        first = cmds.read_flash(stub, 0, FLASH_SIZE)
        second = cmds.read_flash(stub, 0, FLASH_SIZE)
        if first is None or len(first) != FLASH_SIZE or first != second or first[0] != 0xe9:
            raise ValueError("Could not verify two matching full-flash reads with an ESP image header.")
    return first, {
        "schema": 1,
        "operator_confirmed_profile": BOARD,
        "chip": "ESP32-S3",
        "chip_revision": revision,
        "chip_mac": ":".join(f"{byte:02x}" for byte in mac),
        "flash_bytes": FLASH_SIZE,
        "image_sha256": digest(first),
        "boot_region_sha256": digest(first[:0x8000]),
        "partition_sector_sha256": digest(first[0x8000:0x9000]),
    }


def save_backup(folder, image, receipt):
    folder.mkdir(mode=0o700)
    backup = folder / "supplier-flash.bin"
    with backup.open("xb") as destination:
        destination.write(image)
        destination.flush()
        os.fsync(destination.fileno())
    if digest(backup.read_bytes()) != receipt["image_sha256"]:
        raise OSError("Backup file verification failed.")
    with (folder / "private-backup.json").open("x", encoding="utf-8") as metadata:
        json.dump(receipt, metadata, indent=2)
        metadata.write("\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Explicit USB serial port, for example COM3")
    parser.add_argument("--board", required=True, choices=(BOARD,), help="Profile confirmed with Portworld")
    parser.add_argument("--output", required=True, type=Path, help="New private local backup folder")
    args = parser.parse_args()
    if args.output.exists() or not args.output.parent.is_dir():
        parser.error("Choose an unused backup folder under an existing private directory.")

    try:
        import esptool
        from esptool import cmds

        image, receipt = capture(esptool, cmds, args.port)
        save_backup(args.output, image, receipt)
    except (OSError, ImportError, RuntimeError, ValueError) as error:
        parser.exit(1, f"Backup failed: {error}\n")
    print(f"Verified supplier backup saved to {args.output}. Keep both files private.")
    print("No firmware was installed. Power-cycle the panel to return to the supplier app.")


if __name__ == "__main__":
    main()
