"""Generate a closed C route table from the verified Advatek asset package."""

import gzip
import hashlib
import json
import re
import sys
from pathlib import Path


def generate(root: Path) -> str:
    manifest_path = root / "asset-manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest["schemaVersion"] != 1 or manifest["indexAlias"] != "/index.html":
        raise ValueError("Unsupported web asset manifest")

    declarations = []
    entries = []
    routes = set()
    files = {manifest_path}
    gzip_bytes = raw_bytes = 0
    for asset in manifest["assets"]:
        route = asset["route"]
        if (not re.fullmatch(r"/(?:index\.html|assets/[\w.-]+|licenses/[\w.-]+)", route, re.ASCII)
                or route in routes or route.rsplit("/", 1)[-1] in {".", ".."}):
            raise ValueError(f"Invalid or duplicate route {route!r}")
        routes.add(route)
        if asset["file"] != route[1:] + ".gz":
            raise ValueError(f"Unexpected file for {route}")
        path = root / asset["file"]
        if path.resolve() != path or asset["contentEncoding"] != "gzip" or asset["vary"] != "Accept-Encoding":
            raise ValueError(f"Unexpected encoding or path for {route}")
        files.add(path)
        payload = path.read_bytes()
        raw = gzip.decompress(payload)
        if (len(payload) != asset["gzipBytes"] or len(raw) != asset["rawBytes"]
                or hashlib.sha256(raw).hexdigest() != asset["sha256"]):
            raise ValueError(f"Asset verification failed for {route}")
        gzip_bytes += len(payload)
        raw_bytes += len(raw)
        name = f"web_asset_{len(entries)}"
        data = ["    " + ", ".join(f"0x{byte:02x}" for byte in payload[i:i+16]) + ","
                for i in range(0, len(payload), 16)]
        declarations.append(f"static const unsigned char {name}[] = {{\n" + "\n".join(data) + "\n};")
        headers = ", ".join(json.dumps(asset[key]) for key in ("route", "contentType", "cacheControl"))
        entries.append(f"    {{ {headers}, {name}, sizeof({name}) }},")

    if ("/index.html" not in routes or files != {p for p in root.rglob("*") if p.is_file()}
            or gzip_bytes != manifest["gzipBytes"] or raw_bytes != manifest["rawBytes"]
            or gzip_bytes + manifest_path.stat().st_size > 128 * 1024 or raw_bytes > 420 * 1024):
        raise ValueError("Incomplete asset package or storage limit exceeded")
    return "\n\n".join(declarations) + "\n\nstatic const web_asset_t web_assets[] = {\n" + "\n".join(entries) + "\n};\n"


if __name__ == "__main__":
    content = generate(Path(sys.argv[1]).resolve())
    Path(sys.argv[2]).write_text(content, encoding="ascii")
