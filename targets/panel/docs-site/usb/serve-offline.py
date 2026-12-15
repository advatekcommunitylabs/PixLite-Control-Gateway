from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


def gateway_entry(root: Path, mode: str) -> str:
    if (root / "index.html").is_file() and (root / "select-board.mjs").is_file():
        query = "?board=portworld-yc-sm43p-395hsd"
        return "/" + query + ("&mode=stock" if mode == "stock" else "") + "#flash"
    return "/usb/"


class InstallerHandler(SimpleHTTPRequestHandler):
    def send_head(self):
        if self.headers.get("Host") != f"127.0.0.1:{self.server.server_port}":
            self.send_error(403)
            return
        root = Path(self.directory).resolve()
        target = Path(self.translate_path(self.path)).resolve()
        usb = root / "usb"
        allowed = {root / "installation.html", usb}
        if gateway_entry(root, "update") != "/usb/":
            # Provisioning and release files remain restricted to the installer subtree.
            allowed.update((root, root / "index.html", root / "installer.css", root / "workspace.css",
                            root / "theme.mjs", root / "select-board.mjs"))
        if target not in allowed and usb not in target.parents:
            self.send_error(404)
            return None
        return super().send_head()

    def list_directory(self, path):
        self.send_error(404)


if __name__ == "__main__":
    handler = partial(InstallerHandler, directory=Path(__file__).resolve().parent)
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        url = f"http://127.0.0.1:{server.server_port}{gateway_entry(Path(__file__).resolve().parent, 'update')}"
        print(f"Open {url} in Chrome or Edge. Press Ctrl+C here when finished.", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
