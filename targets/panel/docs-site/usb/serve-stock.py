"""Serve the first-install page and issue a fresh identity only to that loopback origin."""
from functools import partial
from hashlib import md5, sha256
from http.server import ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory

from provision_profile import create, pack
from serve_offline import InstallerHandler, gateway_entry


class StockHandler(InstallerHandler):
    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        super().end_headers()

    def do_POST(self):
        host = f"127.0.0.1:{self.server.server_port}"
        if (self.path != "/usb/identity" or self.headers.get("Host") != host
                or self.headers.get("Origin") != f"http://{host}"
                or self.headers.get("X-Advatek-Installer") != "stock-103"
                or self.headers.get("Content-Length", "0") != "0"
                or self.headers.get("Transfer-Encoding") is not None):
            self.send_error(403)
            return
        try:
            with TemporaryDirectory(prefix="advatek-stock-") as work:
                root = Path(work)
                identity = root / "identity"
                image = root / "panel-id.bin"
                # The release uses HTTP for setup. The legacy TLS origin is
                # reserved and equivalent to no routable device address.
                create(identity, "192.0.2.1")
                pack(identity, image, Path(__file__).with_name("generate_nvs.py"))
                data = image.read_bytes()
        except (OSError, ValueError):
            self.send_error(500, "Could not generate the device identity")
            return
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("X-Identity-MD5", md5(data).hexdigest())
        self.send_header("X-Identity-SHA256", sha256(data).hexdigest())
        self.end_headers()
        self.wfile.write(data)


if __name__ == "__main__":
    # Fail at launch with an actionable error if setup is incomplete.
    import importlib.util
    if any(importlib.util.find_spec(name) is None for name in ("cryptography", "esp_idf_nvs_partition_gen")):
        raise SystemExit("Install the included dependencies with START-USB.cmd.")
    handler = partial(StockHandler, directory=Path(__file__).resolve().parent)
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        entry = gateway_entry(Path(__file__).resolve().parent, "stock")
        print(f"Open http://127.0.0.1:{server.server_port}{entry} in Edge. Press Ctrl+C when finished.", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
