#!/usr/bin/env python3
"""Package an isolated Dongle-M ESP32 factory build with its install gates off."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct


BOARD = "sonoff-dongle-m-mg24"
RELEASE_HEADER = Path(__file__).resolve().parents[1] / "core" / "gateway_release.h"
FLASH_BYTES = 0x400000
APP_OFFSET = 0xE0000
FILESYSTEM_OFFSET = 0x3B0000
RECOVERY_MARKER = b"PixLite Gateway USB recovery\r\n\0"
# Select the normal app after installation. The reset-to-factory path uses USB recovery.
BOOT_SELECTION_SHA256 = "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0"
PARTITIONS = (
    (1, 2, 0x9000, 0x5000, b"nvs"),
    (1, 0, 0xE000, 0x2000, b"otadata"),
    (0, 0, 0x10000, 0xD0000, b"safeboot"),
    (0, 16, APP_OFFSET, 0x2D0000, b"app0"),
    (1, 130, FILESYSTEM_OFFSET, 0x50000, b"spiffs"),
)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def read_image(path: Path, limit: int) -> bytes:
    with path.open("rb") as source:
        data = source.read(limit + 1)
    if not data or len(data) > limit:
        raise ValueError(f"Unexpected size for {path.name}")
    return data


def installed_image(path):
    app = read_image(path, FILESYSTEM_OFFSET - APP_OFFSET)
    # These builds append a digest. A matching prefix of an application
    # cannot establish which image is installed.
    if (len(app) < 56 or app[0] != 0xe9 or app[12:14] != b"\0\0"
            or app[23] != 1 or hashlib.sha256(app[:-32]).digest() != app[-32:]):
        raise ValueError("Expected the complete installed ESP32 application including its digest")
    return app


def check_partitions(data: bytes) -> None:
    for index, expected in enumerate(PARTITIONS):
        offset = index * 32
        magic, kind, subtype, address, size, name, flags = struct.unpack_from("<HBBII16sI", data, offset)
        if (magic, flags) != (0x50AA, 0) or (kind, subtype, address, size, name.rstrip(b"\0")) != expected:
            raise ValueError("Factory partition table differs from the Dongle-M layout")
    end = len(PARTITIONS) * 32
    # The partition table format uses MD5 to check its framing, independently of release SHA-256.
    if (data[end:end + 16] != b"\xeb\xeb" + b"\xff" * 14
            or data[end + 16:end + 32] != hashlib.md5(data[:end], usedforsecurity=False).digest()
            or any(byte != 0xFF for byte in data[end + 32:])):
        raise ValueError("Factory partition table checksum is invalid")


def verified_factory(tasmota: Path, digest: str, recovery_digest: str) -> bytes:
    build = tasmota / ".pio" / "build" / "tasmota32"
    factory = read_image(build / "firmware.factory.bin", FILESYSTEM_OFFSET)
    if sha(factory) != digest:
        raise ValueError("Factory image differs from the recorded build digest")
    bootloader = read_image(build / "bootloader.bin", 0x7000)
    partitions = read_image(build / "partitions.bin", 0x1000)
    # The paired framework build can clear the transient PlatformIO recovery directory.
    recovery_file = tasmota / "build_output" / "firmware" / "tasmota32-safeboot.bin"
    if not recovery_file.is_file():
        recovery_file = build.with_name("tasmota32-safeboot") / "firmware.bin"
    recovery = read_image(recovery_file, 0xD0000)
    # Upstream can substitute a network-enabled Safeboot download when the local binary is missing.
    if sha(recovery) != recovery_digest or RECOVERY_MARKER not in recovery:
        raise ValueError("Expected the recorded local USB recovery build")
    app = installed_image(build / "firmware.bin")
    if b"PixLiteProbe" in app:
        raise ValueError("Private Wi-Fi probe cannot be packaged for installation")
    selection = factory[0xE000:0x10000]
    if sha(selection) != BOOT_SELECTION_SHA256:
        raise ValueError("Factory boot selection differs from the pinned build")
    for image in (bootloader, recovery, app):
        if len(image) < 24 or image[0] != 0xE9 or image[12:14] != b"\0\0":
            raise ValueError("Expected a classic ESP32 image")
    check_partitions(partitions)

    # Reconstruct the factory image, including the erased padding and NVS range.
    # This prevents staging an app-only image, a different flash map or a full device backup.
    expected = bytearray(b"\xff" * (APP_OFFSET + len(app)))
    for offset, data in ((0x1000, bootloader), (0x8000, partitions), (0xE000, selection),
                         (0x10000, recovery), (APP_OFFSET, app)):
        expected[offset:offset + len(data)] = data
    if expected != factory:
        raise ValueError("Factory image does not match the verified components and offsets")
    return factory


def package(tasmota: Path, output: Path, revision: str, digest: str, recovery_digest: str, version: str) -> None:
    if not re.fullmatch(r"[0-9a-f]{40}", revision) or any(
        not re.fullmatch(r"[0-9a-f]{64}", value) for value in (digest, recovery_digest)
    ):
        raise ValueError("Supply the full source revision and both SHA-256 digests from the build record")
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(?:-(?:bench|beta)\.[0-9]+)?", version):
        raise ValueError("Use a numeric release version with an optional bench or beta suffix")
    factory = verified_factory(tasmota, digest, recovery_digest)
    release = {
        "schemaVersion": 1, "board": BOARD, "version": version, "sourceRevision": revision,
        "chipFamily": "ESP32", "flashBytes": FLASH_BYTES,
        "parts": [{"path": "firmware-factory.bin", "offset": 0, "bytes": len(factory), "sha256": digest}],
        "qualification": {"sourceRevision": revision, "factorySha256": digest,
                          "browserUsb": False, "boardVerified": False, "restoreVerified": False,
                          "poeBootVerified": False, "mg24Verified": False, "zigbeeCuesVerified": False},
    }
    output.mkdir(parents=True)
    (output / "firmware-factory.bin").write_bytes(factory)
    (output / "release.json").write_text(json.dumps(release, indent=2) + "\n", encoding="utf-8")


def gateway_package_version() -> str:
    header = RELEASE_HEADER.read_text(encoding="utf-8")
    version = re.search(r'^#define PIXLITE_GATEWAY_VERSION "((?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*))"$', header, re.M)
    suffix = re.search(r'^#define PIXLITE_GATEWAY_RELEASE_SUFFIX "((?:-(?:bench|beta)\.[0-9]+)?)"$', header, re.M)
    if not version or len(version[1]) > 31 or not suffix:
        raise ValueError("Invalid shared Gateway release")
    return version[1] + suffix[1]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tasmota", type=Path, help="Prepared Tasmota checkout containing its completed build")
    parser.add_argument("output", type=Path, help="New directory for the pending candidate")
    parser.add_argument("--source-revision", required=True)
    parser.add_argument("--factory-sha256", required=True)
    parser.add_argument("--usb-recovery-sha256", required=True)
    parser.add_argument("--version", default=gateway_package_version(),
                        help="package label override for an archived build (default: shared Gateway release)")
    args = parser.parse_args()
    try:
        package(args.tasmota, args.output, args.source_revision, args.factory_sha256, args.usb_recovery_sha256,
                args.version)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"Dongle-M packaging failed. {error}\n")
    print(f"Staged pending Dongle-M candidate at {args.output.resolve()}")


if __name__ == "__main__":
    main()
