"""Create, embed or pack the local panel HTTPS identity. Keep the output private."""

import csv
import ipaddress
import json
import re
import subprocess
import sys
import tempfile
from datetime import datetime, timedelta, timezone
from pathlib import Path


def create(directory: Path, address: str) -> None:
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID

    ip = ipaddress.IPv4Address(address)
    directory.mkdir()
    now = datetime.now(timezone.utc)
    root_key = ec.generate_private_key(ec.SECP256R1())
    key = ec.generate_private_key(ec.SECP256R1())
    ca_name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "Advatek YC-SM43P Bench CA")])
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, str(ip))])

    def certificate(subject, issuer, public_key):
        return (x509.CertificateBuilder().subject_name(subject).issuer_name(issuer)
                .public_key(public_key).serial_number(x509.random_serial_number())
                .not_valid_before(now - timedelta(hours=1)).not_valid_after(now + timedelta(days=30)))

    ca = (certificate(ca_name, ca_name, root_key.public_key())
          .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
          .add_extension(x509.KeyUsage(False, False, False, False, False, True, True, None, None), critical=True)
          .sign(root_key, hashes.SHA256()))
    leaf = (certificate(name, ca_name, key.public_key())
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
            .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ip)]), critical=False)
            .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
            .sign(root_key, hashes.SHA256()))
    (directory / "panel-ca.pem").write_bytes(ca.public_bytes(serialization.Encoding.PEM))
    (directory / "panel-cert.pem").write_bytes(leaf.public_bytes(serialization.Encoding.PEM))
    (directory / "panel-key.pem").write_bytes(key.private_bytes(
        serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    (directory / "panel-address.txt").write_text(str(ip), encoding="ascii")
    (directory / "panel-code.txt").write_text("000000", encoding="ascii")


def settings(directory: Path) -> tuple[str, str]:
    ip = ipaddress.IPv4Address((directory / "panel-address.txt").read_text(encoding="ascii"))
    code = (directory / "panel-code.txt").read_text(encoding="ascii")
    if not re.fullmatch(r"[0-9]{6}", code):
        raise ValueError("Invalid provisioning code")
    return f"https://{ip}", code


def embed(directory: Path, output: Path) -> None:
    origin, code = settings(directory)
    strings = [
        ("profile_cert", (directory / "panel-cert.pem").read_text(encoding="ascii")),
        ("profile_key", (directory / "panel-key.pem").read_text(encoding="ascii")),
        ("profile_origin", origin),
        ("profile_code", code),
    ]
    output.write_text("\n".join(
        f"static const char {name}[] = {json.dumps(value)};" for name, value in strings
    ) + "\n", encoding="ascii")


def pack(directory: Path, output: Path, generator: Path) -> None:
    from cryptography import x509
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import ec

    origin, code = settings(directory)
    certs = x509.load_pem_x509_certificates((directory / "panel-cert.pem").read_bytes())
    key = serialization.load_pem_private_key((directory / "panel-key.pem").read_bytes(), password=None)
    if len(certs) != 1 or not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ValueError("Expected one panel certificate and a P-256 private key")
    cert = certs[0]
    public = cert.public_key()
    if not isinstance(public, ec.EllipticCurvePublicKey) or public.public_numbers() != key.public_key().public_numbers():
        raise ValueError("Panel certificate and private key do not match")
    san = cert.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    if san.get_values_for_type(x509.IPAddress) != [ipaddress.IPv4Address(origin.removeprefix("https://"))]:
        raise ValueError("Panel certificate must name the provisioned IPv4 address")
    cert_pem = cert.public_bytes(serialization.Encoding.PEM)
    key_pem = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                serialization.NoEncryption())
    if len(cert_pem) >= 2048 or len(key_pem) >= 1024:
        raise ValueError("Panel identity exceeds firmware limits")

    with tempfile.TemporaryDirectory(prefix="advatek-panel-identity-") as temporary:
        work = Path(temporary)
        (work / "cert.pem").write_bytes(cert_pem)
        (work / "key.pem").write_bytes(key_pem)
        with (work / "identity.csv").open("w", encoding="ascii", newline="") as entries:
            csv.writer(entries).writerows([
                ("key", "type", "encoding", "value"), ("advatek_id", "namespace", "", ""),
                ("version", "data", "u8", "1"), ("cert", "file", "string", "cert.pem"),
                ("key", "file", "string", "key.pem"), ("origin", "data", "string", origin),
                ("code", "data", "string", code),
            ])
        result = subprocess.run([sys.executable, str(generator.resolve(strict=True)), "generate",
                                 "identity.csv", "identity.bin", "0x4000"], cwd=work,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if result.returncode:
            raise ValueError("ESP-IDF NVS generation failed")
        image = (work / "identity.bin").read_bytes()
        if len(image) != 0x4000:
            raise ValueError("Unexpected NVS identity image size")
        with output.open("xb") as destination:
            destination.write(image)


if __name__ == "__main__":
    action, folder, argument, *extras = sys.argv[1:]
    if action == "create":
        create(Path(folder), argument)
    elif action == "embed":
        embed(Path(folder), Path(argument))
    elif action == "pack" and len(extras) == 1:
        pack(Path(folder), Path(argument), Path(extras[0]))
    else:
        raise ValueError("Choose create, embed or pack with the ESP-IDF NVS generator")
