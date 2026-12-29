"""The portal of a desktop on a run's own bus, whose file dialog nobody answers: a program that is
told what the player chose was answered by openSU."""

import os
import subprocess
import time
from pathlib import Path

PROGRAM = Path("/usr/libexec/xdg-desktop-portal")
NAME = "org.freedesktop.portal.Desktop"
WAIT_SECONDS = 20.0


class DesktopPortal:
    """The system's xdg-desktop-portal on the bus at `address`, ended with the run."""

    def __init__(self, home: Path, address: str) -> None:
        self._home = home
        self._address = address
        self._process: subprocess.Popen[bytes] | None = None

    def __enter__(self) -> "DesktopPortal":
        if not PROGRAM.exists():
            raise SystemExit(
                "no xdg-desktop-portal: install it with `sudo dnf install xdg-desktop-portal`"
            )
        backends = self._home / "portals"
        backends.mkdir(parents=True, exist_ok=True)
        (backends / "nobody.portal").write_text(
            "[portal]\nDBusName=org.freedesktop.impl.portal.desktop.nobody\n"
            "Interfaces=org.freedesktop.impl.portal.FileChooser;\nUseIn=nobody\n"
        )
        (backends / "nobody-portals.conf").write_text("[preferred]\ndefault=nobody\n")
        with (self._home / "desktop-portal.log").open("wb") as log:
            self._process = subprocess.Popen(
                [str(PROGRAM)],
                env={
                    "PATH": os.environ["PATH"],
                    "HOME": str(self._home),
                    "XDG_RUNTIME_DIR": str(self._home / "run"),
                    "XDG_CURRENT_DESKTOP": "nobody",
                    "XDG_DESKTOP_PORTAL_DIR": str(backends),
                    "DBUS_SESSION_BUS_ADDRESS": self._address,
                },
                stdout=log,
                stderr=log,
            )
        deadline = time.monotonic() + WAIT_SECONDS
        while not self._on_bus():
            if time.monotonic() > deadline or self._process.poll() is not None:
                raise SystemExit(f"xdg-desktop-portal did not start; see {self._home}")
            time.sleep(0.1)
        return self

    def _on_bus(self) -> bool:
        names = subprocess.run(
            ["busctl", f"--address={self._address}", "--no-pager", "--no-legend", "list"],
            check=False,
            capture_output=True,
            text=True,
        ).stdout
        return any(line.split()[:1] == [NAME] for line in names.splitlines())

    def __exit__(self, *_exc: object) -> None:
        if self._process is not None:
            self._process.terminate()
            self._process.wait(timeout=10)
