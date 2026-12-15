"""Run offline signing and preflight fixtures against a built unsigned panel app."""

import argparse
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric import rsa


def key_pair(root: Path, name: str) -> tuple[Path, Path]:
    private = root / f"{name}-private.pem"
    public = root / f"{name}-public.pem"
    key = rsa.generate_private_key(public_exponent=65537, key_size=3072)
    private.write_bytes(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                         serialization.NoEncryption()))
    public.write_bytes(key.public_key().public_bytes(serialization.Encoding.PEM,
                                                      serialization.PublicFormat.SubjectPublicKeyInfo))
    return private, public


def sign(image: Path, private: Path, output: Path) -> None:
    subprocess.run([sys.executable, "-m", "espsecure", "sign_data", "--version", "2",
                    "--keyfile", str(private), "--output", str(output), str(image)],
                   check=True, stdout=subprocess.DEVNULL)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unsigned", type=Path)
    parser.add_argument("--chip-revision", type=int, required=True)
    parser.add_argument("--profile-schema", type=int, required=True)
    parser.add_argument("--storage-layout", type=int, choices=(0, 1, 2), default=0)
    args = parser.parse_args()
    api = runpy.run_path(str(Path(__file__).resolve().parents[1] / "verify_release.py"))
    verify = api["verify_release"]
    with tempfile.TemporaryDirectory(prefix="advatek-signing-fixture-") as temporary:
        root = Path(temporary)
        private, trusted = key_pair(root, "trusted-fixture")
        other, _ = key_pair(root, "other-fixture")
        signed = root / "signed.bin"
        sign(args.unsigned, private, signed)
        release, _ = verify(signed, trusted, args.chip_revision, 0, args.profile_schema, args.storage_layout)
        for layout in {0, 1, 2} - {args.storage_layout}:
            try:
                verify(signed, trusted, args.chip_revision, 0, args.profile_schema, layout)
            except ValueError as error:
                assert "storage layout" in str(error)
            else:
                raise AssertionError("Accepted a different settings storage layout")

        def refuses(path: Path, message: str, current: int = 0, schema: int = args.profile_schema) -> None:
            try:
                verify(path, trusted, args.chip_revision, current, schema, args.storage_layout)
            except ValueError as error:
                if message not in str(error):
                    raise
            else:
                raise AssertionError(f"Expected refusal containing {message}")

        wrong_key = root / "wrong-key.bin"
        sign(args.unsigned, other, wrong_key)
        refuses(wrong_key, "different public key")
        refuses(signed, "newer", current=release)
        refuses(signed, "profile schema", schema=255)

        signed_bytes = signed.read_bytes()
        damaged = root / "damaged.bin"
        contents = bytearray(signed_bytes)
        contents[1024] ^= 1
        damaged.write_bytes(contents)
        refuses(damaged, "signature verification failed")
        damaged.write_bytes(signed_bytes[:-1])
        refuses(damaged, "sector-aligned")
        contents = bytearray(signed_bytes)
        contents[api["RELEASE_DESCRIPTOR_OFFSET"]] ^= 1
        damaged.write_bytes(contents)
        refuses(damaged, "Wrong board profile")
        extra_page = root / "extended-unsigned.bin"
        sector = api["SECTOR_BYTES"]
        extra_page.write_bytes(signed_bytes[:-sector] + b"\xff" * sector)
        extended_signed = root / "extended-signed.bin"
        sign(extra_page, private, extended_signed)
        refuses(extended_signed, "expected app boundary")
    print("Signed app fixture passed: trusted image, wrong key, corruption, truncation, board, schema and release checks.")


if __name__ == "__main__":
    main()
