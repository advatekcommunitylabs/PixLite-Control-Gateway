"""Export reviewed build inputs and the modified Tasmota tree, never a bench directory."""

import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import zipfile

import prepare_sonoff as overlay


def build_input(name):
    # The unused Tiny3x3a font in this SDK carries CC BY-NC-SA terms.
    if Path(name).name == "Tiny3x3a2pt7b.h":
        return False
    # The pinned SDK vendors graphics, audio samples and executables in its
    # example projects. Retain source and legal notices, omit demo assets.
    path = Path(name)
    if path.name.lower().startswith(("license", "licence", "copying", "notice", "copyright")):
        return True
    # LVGL includes debugging/test/lv_test.h from its public header. A
    # directory called "test" is not necessarily optional in vendor code.
    if {"examples", "example"} & {part.lower() for part in path.parts[:-1]}:
        return False
    return path.suffix.lower() not in {
        ".png", ".pdf", ".jpg", ".jpeg", ".gif", ".bmp", ".sf2", ".flac", ".mp3",
        ".opus", ".wav", ".aac", ".ttf", ".woff", ".xlsx", ".o", ".exe", ".ipynb",
        ".tapp", ".bec", ".anim", ".lvfont", ".fnt", ".fzpz", ".fzz", ".xcuserstate",
    }


def comparable(file):
    data = file.read_bytes()
    return data if b"\0" in data else data.replace(b"\r\n", b"\n")


def add_tls_notice(source, built, date):
    # A rebuild from the download already contains this exact comment.
    # Accept either input without ignoring any other source differences.
    body = source.read_bytes()
    if not body.startswith(b"/*"):
        raise ValueError(f"Unexpected upstream notice in {source.name}")
    note = f"/* Modified by Advatek Community Labs on {date} for Gateway TLS key exchange."
    original = comparable(source)
    source.write_bytes(note.encode("ascii") + body[2:])
    if not built.is_file() or comparable(built) not in (original, comparable(source)):
        raise ValueError(f"Different build input {source.name}")


def export(repo, revision, paths, destination):
    # Read Git objects only. A firmware checkout can contain dumps, keys,
    # captured serial traffic and unrelated .pio outputs.
    with subprocess.Popen(["git", "-C", str(repo), "archive", revision, "--", *paths],
                          stdout=subprocess.PIPE) as process:
        with tarfile.open(fileobj=process.stdout, mode="r|") as archive:
            for entry in archive:
                if entry.isdir() or (revision == overlay.UPSTREAM and not build_input(entry.name)):
                    continue
                path = destination / entry.name
                if (not entry.isfile() or not path.resolve().is_relative_to(destination.resolve())
                        or path.suffix.lower() in {".exe", ".bin", ".pfx", ".key", ".pem", ".zip"}):
                    raise ValueError(f"Unexpected source file {entry.name}")
                path.parent.mkdir(exist_ok=True, parents=True)
                path.write_bytes(archive.extractfile(entry).read())
        # Tar readers stop at the end marker. Drain Git's block padding
        # before waiting or a small Windows pipe can block both processes.
        process.stdout.read()
        if process.wait():
            raise ValueError("Could not export pinned source")


def package(args, root):
    build = args.build_dir or args.tasmota
    sdk, cjson, project = root / "Tasmota", root / "cJSON", root / "Gateway"
    export(args.tasmota, overlay.UPSTREAM,
           ["LICENSE.txt", "platformio*.ini", "boards", "include", "lib", "partitions",
            "pins_arduino", "pio-tools", "tasmota", "tools/unishox"], sdk)
    export(args.cjson, overlay.CJSON, ["cJSON.c", "cJSON.h", "LICENSE"], cjson)
    inputs = ["LICENSE", "core", "tools/prepare_sonoff.py", "targets/sonoff/src",
              "targets/sonoff/web", "targets/sonoff/user_config_override.h",
              "targets/sonoff/disabled_upstream_drivers.h"]
    inputs.extend("installer/" + name for name in [
        "theme.mjs", "device-nav.mjs", "progress.mjs", "cue-editor.mjs", "workspace.css",
        "device.css", "device-header.html", "advatek-logo-standard.webp",
        "advatek-logo-white.webp"])
    export(overlay.ROOT, args.source_revision, inputs, project)

    # Compare the editable inputs to this tool's own checkout before use.
    # The SDK below is a clean export. Never read untracked SDK files into it.
    for path in project.rglob("*"):
        if path.is_file() and path.relative_to(project).as_posix() != "tools/prepare_sonoff.py":
            if comparable(path) != comparable(overlay.ROOT / path.relative_to(project)):
                raise ValueError(f"Different Gateway input {path.name}")
    # Validate the same immutable bytes that the archive will contain.
    certificate = project / "advatek-device-root-ca-1.pem"
    certificate.write_bytes(args.ca.read_bytes())
    overlay.apply_overlay(argparse.Namespace(tasmota=sdk, cjson=cjson, ca=certificate))
    date = subprocess.check_output(["git", "-C", str(overlay.ROOT), "show", "-s",
                                    "--format=%cs", args.source_revision], text=True).strip()
    tls_files = {sdk / "lib/lib_ssl/tls_mini/src" / ("WiFiClientSecureLightBearSSL." + ext)
                 for ext in ("h", "cpp")}
    # Insert dated notices within existing LGPL comments to preserve line numbers.
    for file in tls_files:
        add_tls_notice(file, build / file.relative_to(sdk), date)
    # Check the generated tree against the actual build, including the web
    # workspace, USB recovery configuration and upstream integration hooks.
    for file in sdk.rglob("*"):
        if file.is_file() and file not in tls_files:
            built = build / file.relative_to(sdk)
            if not built.is_file() or comparable(file) != comparable(built):
                raise ValueError(f"Different build input {file.relative_to(sdk)}")
    factory = build / ".pio/build/tasmota32/firmware.factory.bin"
    digest = hashlib.sha256(factory.read_bytes()).hexdigest()
    if digest != args.factory_sha256:
        raise ValueError("Factory SHA-256 does not match the reviewed firmware")
    # Keep packaging notices separate from the recorded firmware inputs.
    # This also allows a notice correction without relabelling an older build.
    # Both logo images were compared above. Their current permission notice
    # supersedes the private prototype text at the original firmware revision.
    shutil.copyfile(overlay.ROOT / "installer/brand-notice.txt", project / "installer/brand-notice.txt")
    (root / "LICENSES").mkdir()
    for name in ("Apache-2.0.txt", "LGPL-2.1.txt", "picolibc.txt"):
        shutil.copyfile(overlay.ROOT / "LICENSES" / name, root / "LICENSES" / name)
    for name in ("FIRMWARE-NOTICES.txt", "SDK-NOTICES.txt"):
        shutil.copyfile(overlay.ROOT / "targets/sonoff" / name, root / name)
    (root / "BUILD.txt").write_text(f"""PixLite Control Gateway for SONOFF Dongle-M MG24
Modified by Advatek Community Labs, source dated {date}
Gateway {args.source_revision}
Factory SHA-256 {digest}
Tasmota https://github.com/arendst/Tasmota/tree/{overlay.UPSTREAM}
cJSON https://github.com/DaveGamble/cJSON/tree/{overlay.CJSON}

The combined ESP32 firmware is GPL-3.0-only. See FIRMWARE-NOTICES.txt, Tasmota/LICENSE.txt,
cJSON/LICENSE, Gateway/LICENSE and Gateway/installer/brand-notice.txt.
Tasmota/ contains the prepared sources including the recovery image sources.
Gateway/ contains editable inputs and the original overlay generator.

With PlatformIO Core installed, run from the extracted directory in order.
PlatformIO will fetch the platform, toolchain and library dependencies.

pio run --project-dir Tasmota -e tasmota32-safeboot
pio run --project-dir Tasmota -e tasmota32

The factory image is Tasmota/.pio/build/tasmota32/firmware.factory.bin.
To regenerate the overlay after editing Gateway, check out the upstream
revisions above in fresh Git directories named Tasmota-clean and cJSON-clean.
Run the following with Python 3 from the extracted directory, then use
Tasmota-clean as the project directory in both build commands.

python Gateway/tools/prepare_sonoff.py --tasmota Tasmota-clean --cjson cJSON-clean --ca Gateway/advatek-device-root-ca-1.pem
""", encoding="utf-8", newline="\n")
    with zipfile.ZipFile(args.output, "x") as archive:
        for path in sorted(root.rglob("*")):
            if path.is_file():
                info = zipfile.ZipInfo(path.relative_to(root).as_posix())
                archive.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("tasmota", "cjson", "ca", "output"):
        parser.add_argument("--" + arg, type=Path, required=True)
    parser.add_argument("--source-revision", required=True)
    parser.add_argument("--build-dir", type=Path,
                        help="Compare a clean archive rebuild against the pinned Tasmota Git checkout")
    parser.add_argument("--factory-sha256", required=True)
    args = parser.parse_args()
    if not re.fullmatch("[0-9a-f]{40}", args.source_revision):
        parser.error("Expected a full firmware commit ID")
    overlay.checkout_at(args.tasmota, overlay.UPSTREAM)
    overlay.checkout_at(args.cjson, overlay.CJSON)
    with tempfile.TemporaryDirectory() as folder:
        package(args, Path(folder))


if __name__ == "__main__":
    main()
