"""One hidden Painted Wall run, driven over its loopback control channel."""

import json
import os
import re
import shutil
import subprocess
import time
import urllib.request
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
from typing import Protocol

from tools.screenshots.locations import config_dir

PORT_LINE = re.compile(r"control channel on http://127\.0\.0\.1:(\d+)/")

# Every integration on, so every store shows.
INTEGRATIONS = {
    "integrations": {
        "steam": True,
        "steamMode": "managed",
        "epic": True,
        "gog": True,
        "emulators": True,
        "plugins": True,
    }
}


class Home(Protocol):
    """Where a run's Painted Wall keeps the player's state: its environment and its setup."""

    def environment(self) -> dict[str, str]: ...

    def prepare(self) -> None: ...


@dataclass(frozen=True)
class Profile:
    """A throwaway home: every directory Painted Wall reads or writes for the player lives under
    it."""

    home: Path
    steam_root: Path
    rom_root: Path
    # A directory put first on PATH, for host tools stood in by fixtures.
    tools: Path | None = None
    # Games launch in scopes of the player's systemd user manager, which systemd-run finds
    # through the player's runtime directory and session bus.
    user_session: bool = False
    # The interface theme the run shows (docs/design/interface-themes.md); empty for the default.
    interface_theme: str = ""

    def environment(self) -> dict[str, str]:
        kept = {"DISPLAY", "XAUTHORITY", "PATH", "LANG", "LC_ALL", "LC_TIME", "DISABLE_LSFG"}
        # The screen the run stands for: its size in pixels and its pixels per dp.
        kept |= {"PAINTEDWALL_WIDTH", "PAINTEDWALL_HEIGHT", "PAINTEDWALL_DISPLAY_SCALE"}
        if self.user_session:
            kept |= {"DBUS_SESSION_BUS_ADDRESS", "XDG_RUNTIME_DIR"}
        env = {key: value for key, value in os.environ.items() if key in kept}
        env.update(
            HOME=str(self.home),
            XDG_CONFIG_HOME=str(self.home / ".config"),
            XDG_CACHE_HOME=str(self.home / ".cache"),
            XDG_DATA_HOME=str(self.home / ".local" / "share"),
            XDG_RUNTIME_DIR=str(self.runtime()),
            # macOS keeps the runtime directory under TMPDIR.
            TMPDIR=str(self.runtime()),
            PAINTEDWALL_STEAM_ROOTS=str(self.steam_root),
            PAINTEDWALL_ROM_ROOTS=str(self.rom_root),
            LC_TIME="C.UTF-8",
        )
        if self.tools is not None:
            env["PATH"] = os.pathsep.join(filter(None, (str(self.tools), env.get("PATH"))))
        return env

    def runtime(self) -> Path:
        if self.user_session:
            return Path(os.environ["XDG_RUNTIME_DIR"])
        return self.home / "run"

    def prepare(self) -> None:
        """Makes the runtime directory and, the first time, settings with every integration on."""
        self.runtime().mkdir(parents=True, exist_ok=True, mode=0o700)
        settings = config_dir(self.home) / "settings.json"
        if not settings.exists():
            settings.parent.mkdir(parents=True, exist_ok=True)
            chosen = {"interfaceTheme": self.interface_theme} if self.interface_theme else {}
            settings.write_text(json.dumps(INTEGRATIONS | chosen))


@dataclass(frozen=True)
class RealHome:
    """The player's own home, as their session has it: no overrides, nothing prepared."""

    def environment(self) -> dict[str, str]:
        return dict(os.environ)

    def runtime(self) -> Path:
        return Path(os.environ["XDG_RUNTIME_DIR"])

    def prepare(self) -> None:
        pass


@dataclass(frozen=True)
class HeadlessGamescope:
    """A Gamescope with no output that Painted Wall runs in: the games it launches show there, never
    on the desktop, and its composited screen is read with `gamescopectl screenshot`."""

    executable: Path
    width: int = 1280
    height: int = 720
    refresh: int = 60

    @staticmethod
    def beside(paintedwall: Path, width: int = 1280, height: int = 720) -> "HeadlessGamescope":
        """The Gamescope an installed Painted Wall ships (`<prefix>/libexec/paintedwall/gamescope`),
        else the one on PATH."""
        shipped = paintedwall.resolve().parent.parent / "libexec" / "paintedwall" / "gamescope"
        found = shipped if shipped.is_file() else shutil.which("gamescope")
        if found is None:
            raise SystemExit("no Gamescope: install it with `sudo dnf install gamescope`")
        return HeadlessGamescope(Path(found), width, height)

    def command(self, inner: list[str]) -> list[str]:
        size = ["-W", str(self.width), "-H", str(self.height), "-r", str(self.refresh)]
        return [str(self.executable), "--backend", "headless", *size, "--", *inner]

    @staticmethod
    def environment(base: dict[str, str]) -> dict[str, str]:
        # Unset, not empty: Gamescope would look for a Wayland socket named "" to nest in.
        return {key: value for key, value in base.items() if key != "WAYLAND_DISPLAY"}


class HiddenShell:
    """Painted Wall --hidden, or inside a `HeadlessGamescope` when `nested`; stopped through /quit,
    else by the PID it was started with."""

    def __init__(
        self,
        executable: Path,
        profile: Home,
        log: Path,
        nested: HeadlessGamescope | None = None,
        arguments: tuple[str, ...] = ("--hidden",),
    ) -> None:
        self._executable = executable
        self._profile = profile
        self._log = log
        self._nested = nested
        self._arguments = arguments
        self._process: subprocess.Popen[bytes] | None = None
        self._base = ""

    def __enter__(self) -> "HiddenShell":
        self._profile.prepare()
        self._log.parent.mkdir(parents=True, exist_ok=True)
        command = [str(self._executable), *self._arguments]
        environment = self._profile.environment()
        if self._nested is not None:
            command = self._nested.command(command)
            environment = self._nested.environment(environment)
        with self._log.open("wb") as log:
            self._process = subprocess.Popen(
                command,
                env=environment,
                stdout=log,
                stderr=subprocess.STDOUT,
            )
        self._base = f"http://127.0.0.1:{self._wait_port()}"
        return self

    def __exit__(self, *_exc: object) -> None:
        process = self._process
        if process is None or process.poll() is not None:
            return
        try:
            self.post("/quit", "")
            process.wait(timeout=10)
        except (OSError, subprocess.TimeoutExpired):
            process.kill()
            process.wait(timeout=10)

    def _wait_port(self, timeout: float = 30.0) -> int:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self._process is not None and self._process.poll() is not None:
                status = self._process.returncode
                raise RuntimeError(f"Painted Wall exited with {status}; see {self._log}")
            found = PORT_LINE.search(self._log.read_text(errors="replace"))
            if found:
                return int(found.group(1))
            time.sleep(0.2)
        raise RuntimeError(f"Painted Wall logged no control port in {timeout}s; see {self._log}")

    def _request(self, path: str, body: str | None) -> bytes:
        data = None if body is None else body.encode()
        request = urllib.request.Request(self._base + path, data=data)
        with urllib.request.urlopen(request, timeout=30) as response:
            return response.read()

    @property
    def url(self) -> str:
        """Where the control channel listens, once started."""
        return self._base

    def post(self, path: str, body: str) -> None:
        self._request(path, body)

    def state(self) -> dict[str, object]:
        return json.loads(self._request("/state", None))

    @property
    def pid(self) -> int:
        """Painted Wall's own PID, inside the Gamescope when nested."""
        if self._process is None:
            raise RuntimeError("Painted Wall is not running")
        if self._nested is None:
            return self._process.pid
        # Gamescope starts it through a child of its own, so it is searched for below.
        pending = [self._process.pid]
        while pending:
            parent = pending.pop()
            for task in Path(f"/proc/{parent}/task").iterdir():
                for child in (task / "children").read_text().split():
                    if Path(f"/proc/{child}/exe").resolve() == self._executable.resolve():
                        return int(child)
                    pending.append(int(child))
        raise RuntimeError(f"no Painted Wall under Gamescope {self._process.pid}")

    def screenshot(self, path: Path, timeout: float = 10.0) -> None:
        """The nested Gamescope's composited screen, game and all, written to `path` (PNG)."""
        if self._nested is None:
            raise RuntimeError("only a run inside a HeadlessGamescope has a Gamescope screen")
        control = shutil.which("gamescopectl")
        if control is None:
            raise SystemExit("no gamescopectl: install it with `sudo dnf install gamescope`")
        environ = Path(f"/proc/{self.pid}/environ").read_bytes().split(b"\0")
        socket = next(
            (
                entry.split(b"=", 1)[1].decode()
                for entry in environ
                if entry.startswith(b"GAMESCOPE_WAYLAND_DISPLAY=")
            ),
            None,
        )
        if socket is None:
            raise RuntimeError(f"Painted Wall {self.pid} has no GAMESCOPE_WAYLAND_DISPLAY")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.unlink(missing_ok=True)
        subprocess.run(
            [control, "screenshot", str(path.resolve())],
            env=dict(os.environ, GAMESCOPE_WAYLAND_DISPLAY=socket),
            check=True,
            capture_output=True,
        )
        # Gamescope writes it on its next composite, after gamescopectl returns, then logs it.
        saved = f"Screenshot saved to {path.resolve()}"
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if saved in self._log.read_text(errors="replace"):
                return
            time.sleep(0.1)
        raise RuntimeError(
            f"Gamescope wrote no screenshot to {path} in {timeout}s; see {self._log}"
        )

    def frame(self) -> bytes:
        return self._request("/frame.png", None)

    def frame_rgba(self) -> tuple[int, int, bytes]:
        """The next frame unencoded, as its width, height and RGBA bytes."""
        with urllib.request.urlopen(self._base + "/frame.rgba", timeout=30) as response:
            width = int(response.headers["X-PaintedWall-Width"])
            height = int(response.headers["X-PaintedWall-Height"])
            return width, height, response.read()

    def fetch(self, url: str) -> bytes:
        """Another loopback channel's answer, such as the running game's runner."""
        with urllib.request.urlopen(url, timeout=30) as response:
            return response.read()

    def press(self, *buttons: str, settle: float = 0.35) -> None:
        """Taps each button in turn; `guide+a` holds Guide while A is tapped."""
        for button in buttons:
            self.post("/input", button)
            time.sleep(settle)

    def key(self, combo: str, settle: float = 0.35) -> None:
        self.post("/key", combo)
        time.sleep(settle)

    def type_text(self, text: str) -> None:
        self.post("/text", text)

    def wait_until(
        self, holds: Callable[[dict[str, object]], bool], what: str, timeout: float = 20.0
    ) -> dict[str, object]:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            state = self.state()
            if holds(state):
                return state
            time.sleep(0.05)
        raise RuntimeError(f"state never showed {what}: {self.state()}")

    def wait_for(self, field: str, value: object, timeout: float = 20.0) -> dict[str, object]:
        return self.wait_until(
            lambda state: state.get(field) == value, f"{field}={value!r}", timeout
        )
