"""Preflight a signed 395HSD application using the pinned ESP-IDF environment."""

import argparse
import hashlib
from io import BytesIO
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.hazmat.primitives.serialization import load_pem_public_key
from esptool import FatalError
from esptool.bin_image import ESP32S3FirmwareImage

SLOT_BYTES = 5 * 1024 * 1024
SECTOR_BYTES = 4096
SIGNATURE_BLOCK_BYTES = 1216
RSA_KEY_OFFSET = 36
RSA_KEY_BYTES = 776
APP_DESCRIPTOR_OFFSET = 24 + 8
RELEASE_DESCRIPTOR_OFFSET = APP_DESCRIPTOR_OFFSET + 256
RELEASE_DESCRIPTOR = struct.Struct("<24sIBBBB")
BOARD = b"YC-SM43P/395HSD".ljust(24, b"\0")


def espsecure(*arguments: str) -> bool:
    return subprocess.run([sys.executable, "-m", "espsecure", *arguments],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False).returncode == 0


def verify_image_payload(payload: bytes) -> None:
    try:
        parsed = ESP32S3FirmwareImage(BytesIO(payload))
    except (FatalError, struct.error, TypeError) as error:
        raise ValueError("Invalid ESP32-S3 application payload") from error
    if (not parsed.append_digest or parsed.checksum != parsed.calculate_checksum() or
            parsed.stored_digest != parsed.calc_digest):
        raise ValueError("Invalid ESP32-S3 application checksum or digest")
    end = parsed.data_length + 32
    padding = (-end) % SECTOR_BYTES
    if len(payload) != end + padding or payload[end:] != b"\xff" * padding:
        raise ValueError("Signature sector is outside the expected app boundary")


def verify_release(path: Path, public_key: Path, chip_revision: int,
                   current_release: int, profile_schema: int, storage_layout: int = 0) -> tuple[int, str]:
    if not (0 <= chip_revision <= 65535 and 0 <= current_release <= 0xffffffff and 1 <= profile_schema <= 255 and
            type(storage_layout) is int and storage_layout in (0, 1, 2)):
        raise ValueError("Invalid target revision, release or profile schema")
    with path.open("rb") as source:
        image = source.read(SLOT_BYTES + 1)
    if len(image) < 2 * SECTOR_BYTES or len(image) > SLOT_BYTES or len(image) % SECTOR_BYTES:
        raise ValueError("Expected a sector-aligned signed app that fits a 5 MiB slot")
    chip_id, = struct.unpack_from("<H", image, 12)
    min_revision, max_revision = struct.unpack_from("<HH", image, 15)
    if image[0] != 0xe9 or not 1 <= image[1] <= 16 or chip_id != 9:
        raise ValueError("Expected an ESP32-S3 app header")
    if not min_revision <= chip_revision <= max_revision:
        raise ValueError("App does not support this chip revision")
    segment_length, = struct.unpack_from("<I", image, 28)
    magic, = struct.unpack_from("<I", image, APP_DESCRIPTOR_OFFSET)
    if (magic != 0xabcd5432 or
            not 256 + RELEASE_DESCRIPTOR.size <= segment_length <= len(image) - APP_DESCRIPTOR_OFFSET - SECTOR_BYTES):
        raise ValueError("Missing application descriptor")
    board, release, descriptor_version, minimum, maximum, reserved = RELEASE_DESCRIPTOR.unpack_from(
        image, RELEASE_DESCRIPTOR_OFFSET)
    if board != BOARD or (descriptor_version, reserved) not in ((1, 0), (2, 1), (2, 2)):
        raise ValueError("Wrong board profile or release descriptor version")
    if reserved != storage_layout:
        raise ValueError("App requires a different settings storage layout; use wired migration first")
    if not 1 <= minimum <= profile_schema <= maximum:
        raise ValueError("App does not support the saved profile schema")
    if release <= current_release:
        raise ValueError("App release must be newer than the current release")
    signature = image[-SECTOR_BYTES:]
    if (signature[:2] != b"\xe7\x02" or
            signature[SIGNATURE_BLOCK_BYTES:] != b"\xff" * (SECTOR_BYTES - SIGNATURE_BLOCK_BYTES)):
        raise ValueError("Expected one RSA signature block in the first position")
    pem = public_key.read_bytes()
    key = load_pem_public_key(pem)
    if not isinstance(key, rsa.RSAPublicKey) or key.key_size != 3072:
        raise ValueError("Expected the trusted RSA-3072 public key")
    with tempfile.TemporaryDirectory(prefix="advatek-signed-app-") as temporary:
        # Verify the exact bytes whose descriptor was inspected above.
        candidate = Path(temporary) / "candidate.bin"
        candidate.write_bytes(image)
        trusted = Path(temporary) / "trusted.pem"
        trusted.write_bytes(pem)
        digest = Path(temporary) / "key.digest"
        if not espsecure("digest_sbv2_public_key", "--keyfile", str(trusted), "--output", str(digest)):
            raise ValueError("Could not encode the trusted public key")
        if hashlib.sha256(signature[RSA_KEY_OFFSET:RSA_KEY_OFFSET + RSA_KEY_BYTES]).digest() != digest.read_bytes():
            raise ValueError("App signature block uses a different public key")
        if not espsecure("verify_signature", "--version", "2", "--keyfile", str(trusted), str(candidate)):
            raise ValueError("App signature verification failed")
    verify_image_payload(image[:-SECTOR_BYTES])
    return release, hashlib.sha256(image).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("public_key", type=Path)
    parser.add_argument("--chip-revision", type=int, required=True, help="Major times 100 plus minor")
    parser.add_argument("--current-release", type=int, required=True)
    parser.add_argument("--profile-schema", type=int, required=True)
    parser.add_argument("--storage-layout", type=int, choices=(0, 1, 2), default=0)
    args = parser.parse_args()
    try:
        release, digest = verify_release(args.image, args.public_key, args.chip_revision,
                                         args.current_release, args.profile_schema, args.storage_layout)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Verified release {release}, SHA-256 {digest}")


if __name__ == "__main__":
    main()
