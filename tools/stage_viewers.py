"""Checks that a viewer that hangs or dies on a stage's PipeWire node leaves the picture running.

Starts a PipeWire of its own and a hidden Gamescope with a moving picture, attaches one viewer that
stays, then others that ask for another format, leave, are killed or stop answering. Prints the
staying viewer's frames a second beside and after each, and exits 1 when they fall below half.
Needs gst-launch-1.0 with pipewiresrc, pw-link and glxgears; touches no PipeWire or display in use.
"""

import argparse
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable
from pathlib import Path
from typing import TypeVar

Found = TypeVar("Found")

# What the second viewer does: the caps it asks for, and the signal it ends with.
VIEWERS = {
    "another-format": ("video/x-raw,format=NV12", signal.SIGINT),
    "leaves": ("", signal.SIGINT),
    "killed": ("", signal.SIGKILL),
    "hangs": ("", signal.SIGSTOP),
}


class Session:
    """A private PipeWire and the programs on it, ended together."""

    def __init__(self, folder: Path) -> None:
        self.folder = folder
        self.programs: list[subprocess.Popen[bytes]] = []
        shared = ("WAYLAND_DISPLAY", "DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "PIPEWIRE_REMOTE")
        self.env = {name: value for name, value in os.environ.items() if name not in shared}
        self.env |= {
            "XDG_RUNTIME_DIR": str(folder),
            "PIPEWIRE_RUNTIME_DIR": str(folder),
            "DBUS_SESSION_BUS_ADDRESS": "disabled:",
        }

    def start(self, name: str, *words: str) -> subprocess.Popen[bytes]:
        with (self.folder / f"{name}.log").open("w") as log:
            program = subprocess.Popen(
                words, env=self.env, stdout=log, stderr=log, start_new_session=True
            )
        self.programs.append(program)
        return program

    def log(self, name: str) -> str:
        return (self.folder / f"{name}.log").read_text(errors="replace")

    def ports(self, way: str) -> list[str]:
        words = ["pw-link", way]
        return subprocess.run(
            words, env=self.env, capture_output=True, text=True, check=True
        ).stdout.split()

    def view(self, name: str, caps: str) -> subprocess.Popen[bytes]:
        source = ["pipewiresrc", "autoconnect=false", f"stream-properties=p,node.name={name}", "!"]
        sink = ["fpsdisplaysink", "text-overlay=false", "video-sink=fakesink", "sync=false"]
        words = ["gst-launch-1.0", "-v", *source, *([caps, "!"] if caps else []), *sink]
        viewer = self.start(name, "stdbuf", "-oL", *words)
        taken = until(lambda: [p for p in self.ports("-i") if p.startswith(f"{name}:")])
        given = [p for p in self.ports("-o") if p.startswith("gamescope:")]
        subprocess.run(["pw-link", given[0], taken[0]], env=self.env, check=True)
        return viewer

    def frames(self, name: str) -> int:
        counts = re.findall(r"rendered: (\d+)", self.log(name))
        return int(counts[-1]) if counts else 0

    def rate(self, name: str, seconds: float = 3) -> float:
        before = self.frames(name)
        time.sleep(seconds)
        return (self.frames(name) - before) / seconds

    def end(self) -> None:
        for program in reversed(self.programs):
            if program.poll() is None:
                os.killpg(program.pid, signal.SIGKILL)
                program.wait()


def until(found: Callable[[], Found], seconds: float = 20) -> Found:
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if result := found():
            return result
        time.sleep(0.2)
    raise SystemExit("stage_viewers: nothing came up in time")


def check(session: Session, gamescope: Path, times: int) -> bool:
    session.start("pipewire", "pipewire")
    until((session.folder / "pipewire-0").exists)
    size = ["-W", "1280", "-H", "720", "-w", "1280", "-h", "720"]
    session.start("stage", str(gamescope), "--backend", "headless", *size, "--", "glxgears")
    until(lambda: "node ID:" in session.log("stage"))
    session.view("stays", "")
    until(lambda: session.frames("stays") > 20)
    alone = session.rate("stays")
    print(f"alone: {alone:.0f} a second", flush=True)
    good = True
    for kind, (caps, leaving) in VIEWERS.items():
        for turn in range(times):
            viewer = session.view(f"{kind}-{turn}", caps)
            time.sleep(2)
            beside = session.rate("stays")
            os.killpg(viewer.pid, leaving)
            time.sleep(1)
            after = session.rate("stays")
            print(f"{kind}: {beside:.0f} beside it, {after:.0f} after", flush=True)
            good = good and min(beside, after) > alone / 2
    return good


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("gamescope", type=Path, help="the Gamescope to check")
    parser.add_argument("--times", type=int, default=3, help="viewers of each kind (default 3)")
    args = parser.parse_args()
    base = os.environ.get("XDG_RUNTIME_DIR")
    with tempfile.TemporaryDirectory(prefix="viewers-", dir=base) as folder:
        session = Session(Path(folder))
        try:
            return 0 if check(session, args.gamescope, args.times) else 1
        finally:
            session.end()


if __name__ == "__main__":
    sys.exit(main())
