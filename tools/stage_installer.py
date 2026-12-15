#!/usr/bin/env python3
"""Stage the installer selector with the released, signed Touch Panel USB flow."""

import argparse
import hashlib
import json
import re
from pathlib import Path, PurePosixPath
import shutil
import zipfile


SOURCE = Path(__file__).resolve().parents[1] / "installer"
PANEL_ARCHIVE_SHA256 = "0c2bbbfdb3acd2b82471a0c55db2ad6f55cb849b9623176aaafbf3a42e469a98"
PANEL_SLOT = 'data-panel-update=""'


def panel_files(panel: Path) -> dict[PurePosixPath, bytes]:
    # Pin the whole published package, including its JavaScript, not just its app.bin.
    with panel.open("rb") as source:
        if hashlib.file_digest(source, "sha256").hexdigest() != PANEL_ARCHIVE_SHA256:
            raise ValueError("Expected the published Touch Panel candidate 103 signed USB ZIP")
        source.seek(0)
        with zipfile.ZipFile(source) as archive:
            files = {}
            for entry in archive.infolist():
                path = PurePosixPath(entry.filename)
                # The updater links up one directory to its original recovery guide.
                selected = path == PurePosixPath("installation.html") or (path.parts and path.parts[0] == "usb")
                if not selected or entry.is_dir():
                    continue
                if ".." in path.parts or any("\\" in part or ":" in part for part in path.parts) or path in files:
                    raise ValueError("Invalid Touch Panel archive path")
                files[path] = archive.read(entry)

    required = {PurePosixPath(name) for name in ("installation.html", "usb/index.html", "usb/release.json", "usb/app.bin")}
    if not required <= files.keys():
        raise ValueError("The Touch Panel package is incomplete")
    return files


def workspace_icons(panel_root: Path, output: Path) -> dict[str, str]:
    # Only insert the pinned PrimeIcons subset, with local artwork and no font.
    source = panel_root / "docs/assets/primeicons"
    index = json.loads((source / "sources.json").read_text(encoding="utf-8"))
    pins = {entry["file"]: entry["sha256"] for entry in index["files"]}
    icons = {}
    for name in ("th-large", "cog", "server", "sliders-h", "list", "replay", "moon", "sun"):
        file = name + ".svg"
        data = (source / file).read_bytes()
        if hashlib.sha256(data).hexdigest() != pins[file]:
            raise ValueError("PrimeIcons source differs from its pin: " + file)
        icons[name] = data.decode("utf-8").replace("<svg ", '<svg aria-hidden="true" ', 1)
    shutil.copyfile(source / "LICENSE", output / "primeicons-license.txt")
    return icons


def stage(panel: Path | None, output: Path) -> None:
    files = panel_files(panel) if panel else {}
    index = (SOURCE / "index.html").read_text(encoding="utf-8")
    if index.count(PANEL_SLOT) != 1:
        raise ValueError("The installer page is missing the Touch Panel slot")
    if files:
        index = index.replace(PANEL_SLOT, 'data-panel-update="touch-panel/usb/index.html"')

    # Write into a new directory so an existing test or release cannot be changed in place.
    output.mkdir(parents=True)
    shutil.copyfile(SOURCE.parent / "LICENSE", output / "gateway-license.txt")
    # The direct USB server and packaged site use identical static headers.
    # Reject a stale copy before it can ship under a different brand treatment.
    panel_root = SOURCE.parent / "targets" / "panel"
    for name in ("advatek-logo-standard.webp", "advatek-logo-white.webp", "brand-notice.txt"):
        reference = (panel_root / "docs/assets/advatek/NOTICE.txt" if name == "brand-notice.txt"
                     else panel_root / "mock/assets" / name)
        if (SOURCE / name).read_bytes() != reference.read_bytes():
            raise ValueError("Installer branding differs from the panel: " + name)
        shutil.copyfile(SOURCE / name, output / name)
    icons = workspace_icons(panel_root, output)
    theme = ('<span class="brand-light">' + icons["moon"] + '</span>'
             '<span class="brand-dark">' + icons["sun"] + '</span>')
    for name, html in (("index.html", index), ("setup.html", (SOURCE / "setup.html").read_text(encoding="utf-8"))):
        html = html.replace('<span aria-hidden="true">◐</span>', theme)
        html = re.sub(r'<a [^>]*data-icon="([a-z-]+)"[^>]*>', lambda m: m[0] + icons[m[1]], html)
        (output / name).write_text(html, encoding="utf-8")
    for filename in ("installer.css", "workspace.css", "theme.mjs", "select-board.mjs", "setup.mjs", "sonoff-usb.mjs", "backup-format.mjs", "osc-settings.mjs", "progress.mjs"):
        shutil.copyfile(SOURCE / filename, output / filename)
    usb = SOURCE.parent / "targets" / "contact" / "docs-site" / "installer"
    # Candidate images are staged separately once the exact release is approved.
    shutil.copytree(usb, output / "usb", ignore=shutil.ignore_patterns("releases", "esp-web-tools"))
    for path, data in files.items():
        target = output.joinpath("touch-panel", *path.parts)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("panel_zip", nargs="?", type=Path, help="Optional signed Touch Panel candidate 103 ZIP for an internal preview")
    parser.add_argument("output", type=Path, help="New directory for the private installer preview")
    args = parser.parse_args()
    try:
        stage(args.panel_zip, args.output)
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        parser.exit(1, f"Installer staging failed. {error}\n")
    print(f"Staged installer preview at {args.output.resolve()}")


if __name__ == "__main__":
    main()
