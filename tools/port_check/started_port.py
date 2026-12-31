"""A running port and the socket openSU would give it, each line checked against the contract."""

import json
import os
import socket
import subprocess
import tempfile
import time
from collections.abc import Callable
from pathlib import Path

from tools.plugin_check.contract import Contract

VARIABLE = "OPENSU_PORT_SOCKET"


class BrokenPort(Exception):
    """The port did something the contract does not allow."""


class StartedPort:
    def __init__(
        self, command: list[str], timeout: float, changes: list[dict], resumes: bool = False
    ) -> None:
        self._contract = Contract("port", "fromPort")
        self._timeout = timeout
        self._last_id = 0
        self._read = b""
        self.changed: list[str] = []
        self._folder = tempfile.TemporaryDirectory(prefix="port-check-")
        path = Path(self._folder.name) / "port.sock"
        self._line: socket.socket | None = None
        self._ends: dict[str, str] = {}
        self._door = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self._door.bind(str(path))
        self._door.listen(1)
        try:
            self._process = subprocess.Popen(command, env={**os.environ, VARIABLE: str(path)})
        except OSError as error:
            self._door.close()
            self._folder.cleanup()
            raise BrokenPort(f"{command[0]} does not start: {error.strerror}") from error
        try:
            self._connect()
            hello = {"contracts": [1], "options": changes}
            if resumes:
                hello["start"] = {"play": "resume"}
            self.hello = self.result("hello", hello)
        except BrokenPort:
            self.close()
            raise

    def _connect(self) -> None:
        self._door.settimeout(0.1)
        until = time.monotonic() + self._timeout
        while self._line is None:
            if self._process.poll() is not None:
                raise BrokenPort(f"it ended with status {self._process.returncode}")
            if time.monotonic() > until:
                raise BrokenPort(f"it did not connect to {VARIABLE} in {self._timeout:g} s")
            try:
                self._line = self._door.accept()[0]
            except TimeoutError:
                continue

    def ask(self, request: str, params: dict | None = None) -> dict:
        """The whole answer line."""
        self._last_id += 1
        asked = {"id": self._last_id, "request": request}
        if params is not None:
            asked["params"] = params
        until = time.monotonic() + self._timeout
        try:
            self._line.sendall(json.dumps(asked).encode() + b"\n")
        except OSError as error:
            raise BrokenPort(f"it closed the socket before {request}") from error
        while True:
            line = self._next(until, request)
            if "changed" in line:
                self._note(line)
                continue
            if line["id"] != self._last_id:
                raise BrokenPort(f"it answered request {line['id']}, not {self._last_id}")
            if "result" in line:
                faults = self._contract.result_faults(request, line["result"])
                if faults:
                    raise BrokenPort(f"its {request} result: {'; '.join(faults)}")
            return line

    def result(self, request: str, params: dict | None = None) -> dict:
        line = self.ask(request, params)
        if "error" in line:
            raise BrokenPort(f"{request} failed: {line['error']['message']}")
        return line["result"]

    def until(self, request: str, result: dict, holds: Callable[[dict], bool]) -> dict:
        """`result`, or what `request` says once it holds, asked at each change the port tells."""
        until = time.monotonic() + self._timeout
        self.changed = [what for what in self.changed if what != request]
        while not holds(result):
            while request not in self.changed:
                line = self._next(until, request)
                if "changed" not in line:
                    raise BrokenPort("it answers what was not asked")
                self._note(line)
            self.changed.remove(request)
            result = self.result(request)
        return result

    def told(self, what: str) -> str:
        """Waits for the end of a `suspend` or `resume`; why it was refused, or an empty string."""
        until = time.monotonic() + self._timeout
        while what not in self._ends:
            line = self._next(until, f"the end of {what}")
            if "changed" not in line:
                raise BrokenPort("it answers what was not asked")
            self._note(line)
        return self._ends.pop(what)

    def _note(self, line: dict) -> None:
        self.changed.append(line["changed"])
        if line["changed"] in ("suspend", "resume"):
            self._ends[line["changed"]] = line.get("refused", "")

    def _next(self, until: float, request: str) -> dict:
        while b"\n" not in self._read:
            self._line.settimeout(max(0.01, until - time.monotonic()))
            try:
                got = self._line.recv(65536)
            except TimeoutError:
                raise BrokenPort(f"{request} was not answered in {self._timeout:g} s") from None
            except OSError:
                got = b""
            if not got:
                raise BrokenPort(f"it closed the socket while {request} was open")
            self._read += got
        text, self._read = self._read.split(b"\n", 1)
        try:
            line = json.loads(text)
        except ValueError:
            raise BrokenPort(f"a line of it is not JSON: {text[:200]!r}") from None
        faults = self._contract.line_faults(line)
        if faults:
            raise BrokenPort(f"{text.decode(errors='replace')[:200]}: {'; '.join(faults)}")
        return line

    def ends(self) -> None:
        """Waits for the port to close by itself."""
        try:
            status = self._process.wait(self._timeout)
        except subprocess.TimeoutExpired:
            raise BrokenPort(f"it still runs {self._timeout:g} s after it suspended") from None
        if status:
            raise BrokenPort(f"it ended with status {status} after it suspended")

    def leave(self) -> None:
        """Closes the socket, after which the game has to go on."""
        self._line.close()
        try:
            status = self._process.wait(1)
        except subprocess.TimeoutExpired:
            return
        raise BrokenPort(f"it ended with status {status} when openSU closed the socket")

    def close(self) -> None:
        if self._line is not None:
            self._line.close()
        self._door.close()
        if self._process.poll() is None:
            self._process.terminate()
            try:
                self._process.wait(5)
            except subprocess.TimeoutExpired:
                self._process.kill()
                self._process.wait()
        self._folder.cleanup()
