"""A made-up plugins' repository on this machine, written and signed by the tool the real one is."""

import json
import platform
import shutil
import subprocess
import threading
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from tools import plugin_index, signed_feed

ABOUT = {"author": "openSU", "licence": "MIT", "note": "Your Epic Games library"}


class PluginRepository:
    """`plugin`'s folder offered as GitHub would offer it: `<address>/<commit or branch>/<path>`."""

    def __init__(self, root: Path, plugin: Path) -> None:
        self._root = root
        folder = root / "plugins" / plugin.name
        shutil.copytree(plugin, folder / f"linux-{platform.machine()}")
        (folder / plugin_index.ABOUT).write_text(json.dumps(ABOUT))
        self._git("init", "-q")
        self._git("add", "-A")
        self._git("-c", "user.name=A run", "-c", "user.email=run@localhost", "commit", "-qm", "it")
        key = root / ".git" / "key.pem"
        self.key = signed_feed.new_key(key).hex()
        plugin_index.write(root)
        signed_feed.sign(root / plugin_index.INDEX, key)
        self._server = ThreadingHTTPServer(("127.0.0.1", 0), self._handler())
        self.address = f"http://127.0.0.1:{self._server.server_port}"

    def _git(self, *arguments: str) -> None:
        subprocess.run(["git", "-C", str(self._root), *arguments], check=True)

    def _handler(self) -> type[SimpleHTTPRequestHandler]:
        root = self._root

        class Handler(SimpleHTTPRequestHandler):
            def translate_path(self, path: str) -> str:
                return str(root / path.lstrip("/").partition("/")[2])

            def log_message(self, format: str, *args: object) -> None:
                pass

        return Handler

    def __enter__(self) -> "PluginRepository":
        threading.Thread(target=self._server.serve_forever, daemon=True).start()
        return self

    def __exit__(self, *_: object) -> None:
        self._server.shutdown()
        self._server.server_close()
