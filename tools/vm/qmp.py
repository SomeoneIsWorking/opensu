"""QMP client: the guest's screen, its power, and the key a Windows installer waits for."""

import json
import socket
from pathlib import Path


class QmpError(RuntimeError):
    pass


class Qmp:
    def __init__(self, socket_path: Path):
        self._path = socket_path
        self._sock: socket.socket | None = None
        self._reader = None

    def __enter__(self) -> "Qmp":
        self.connect()
        return self

    def __exit__(self, *_exc) -> None:
        self.close()

    def connect(self) -> None:
        self._sock = socket.socket(socket.AF_UNIX)
        self._sock.settimeout(30)
        self._sock.connect(str(self._path))
        self._reader = self._sock.makefile("r")
        self._reader.readline()
        self.execute("qmp_capabilities")

    def close(self) -> None:
        # The reader holds the socket open too; QMP takes one client at a time.
        if self._reader is not None:
            self._reader.close()
            self._reader = None
        if self._sock is not None:
            self._sock.close()
            self._sock = None

    def execute(self, command: str, **arguments):
        assert self._sock is not None and self._reader is not None
        message = {"execute": command}
        if arguments:
            message["arguments"] = arguments
        self._sock.sendall((json.dumps(message) + "\n").encode())
        while True:
            reply = json.loads(self._reader.readline())
            if "return" in reply:
                return reply["return"]
            if "error" in reply:
                raise QmpError(f"{command}: {reply['error']['desc']}")

    def screendump(self, path: Path) -> Path:
        path.parent.mkdir(parents=True, exist_ok=True)
        self.execute("screendump", filename=str(path), format="png")
        return path

    def send_key(self, keys: list[str], hold_ms: int = 80) -> None:
        self.execute(
            "send-key",
            keys=[{"type": "qcode", "data": key} for key in keys],
            **{"hold-time": hold_ms},
        )

    def powerdown(self) -> None:
        self.execute("system_powerdown")

    def quit(self) -> None:
        self.execute("quit")
