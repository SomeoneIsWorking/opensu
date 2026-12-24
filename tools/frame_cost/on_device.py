"""One measured start of a game on an openSU device; copied and run there by `device.py`.

Standard library only. Reads a job as one JSON line on stdin and gives up when that stdin closes.
The game is started through openSU with every sound output muted, and the layer is installed for
this program alone. Whatever happens, the game is closed and its files, the sound and the layer are
put back as they were.
"""

import ctypes
import glob
import hashlib
import json
import os
import re
import select
import shutil
import signal
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

HOME = Path.home()
WORK = HOME / ".cache/frame-cost"
MANIFEST = HOME / ".local/share/vulkan/implicit_layer.d/frame_cost.json"
OPENSU = "http://127.0.0.1:7311"
TOKEN = Path(f"/run/user/{os.getuid()}/opensu/control-7311.token")
TOO_HOT, HOT_FOR = 88, 15
# Every start begins no warmer than this: openSU holds the power of a device that is warm already.
COOL, COOLS_FOR = 55, 480
# Batches that must be alike, and how alike, for a machine that has settled.
SETTLED, STILL = 10, 0.05
# The power the chip may draw for good, and how far over it a draw is still no boost.
LASTING = "/sys/class/firmware-attributes/*/attributes/ppt_pl1_spl/current_value"
OVER_LASTING = 1.0
STOPS = (signal.SIGTERM, signal.SIGHUP, signal.SIGINT)


class Stopped(Exception):
    """The run cannot go on; the text says why."""


def say(*words) -> None:
    print(*words, flush=True)


def output(*command: str) -> str:
    return subprocess.run(command, capture_output=True, text=True).stdout


def state() -> dict:
    with urllib.request.urlopen(f"{OPENSU}/state", timeout=5) as answer:
        return json.load(answer)


def post(path: str, body: str = "x") -> None:
    headers = {"X-OpenSU-Token": TOKEN.read_text().strip()}
    request = urllib.request.Request(OPENSU + path, body.encode(), headers)
    try:
        urllib.request.urlopen(request, timeout=15).read()
    except urllib.error.HTTPError as error:
        raise Stopped(f"openSU refused {path} {body}: {error.read().decode()}") from error


def digest(file: Path) -> str:
    return hashlib.sha256(file.read_bytes()).hexdigest()


def running(program: str) -> int | None:
    for comm in glob.glob("/proc/[0-9]*/comm"):
        try:
            if Path(comm).read_text().startswith(program):
                return int(comm.split("/")[2])
        except OSError:
            continue
    return None


class Hands:
    """Presses keys and clicks on the X display the game draws to; openSU passes none on while its
    screen is dark."""

    def __init__(self, pid: int) -> None:
        said = Path(f"/proc/{pid}/environ").read_bytes().split(b"\0")
        display = next(entry[8:] for entry in said if entry.startswith(b"DISPLAY="))
        self._x11 = ctypes.CDLL("libX11.so.6")
        self._test = ctypes.CDLL("libXtst.so.6")
        self._x11.XOpenDisplay.restype = ctypes.c_void_p
        self._x11.XStringToKeysym.restype = ctypes.c_ulong
        self._x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self._x11.XFlush.argtypes = self._x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        # Python's int is a C int by default, too small for the display's pointer.
        numbers = [ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self._test.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, *numbers]
        self._test.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, *numbers]
        self._test.XTestFakeMotionEvent.argtypes = [
            ctypes.c_void_p,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_ulong,
        ]
        self._display = self._x11.XOpenDisplay(display)
        if not self._display:
            raise Stopped(f"cannot open the game's display {display.decode()}")

    def _press(self, fake, what: int) -> None:
        for down in (1, 0):
            fake(self._display, what, down, 0)
            self._x11.XFlush(self._display)
            time.sleep(0.2)

    def key(self, name: str) -> None:
        code = self._x11.XKeysymToKeycode(self._display, self._x11.XStringToKeysym(name.encode()))
        self._press(self._test.XTestFakeKeyEvent, code)

    def click(self, x: int, y: int) -> None:
        self._test.XTestFakeMotionEvent(self._display, -1, x, y, 0)
        self._x11.XFlush(self._display)
        time.sleep(0.3)
        self._press(self._test.XTestFakeButtonEvent, 1)


class Silence:
    """Mutes each sound output as it appears; `end` gives the sound back to those it muted."""

    def __init__(self) -> None:
        self._muted: set[str] = set()
        self._over = threading.Event()
        self._mute()
        self._thread = threading.Thread(target=self._watch, daemon=True)
        self._thread.start()

    @staticmethod
    def _outputs() -> dict[str, str]:
        found, at, name = {}, "", ""
        for line in output("pw-cli", "ls", "Node").splitlines():
            if match := re.match(r"\s*id (\d+),", line):
                at, name = match[1], ""
            elif match := re.search(r'node\.name = "(.*)"', line):
                name = match[1]
            elif 'media.class = "Audio/Sink"' in line:
                found[name] = at
        return found

    def _mute(self) -> None:
        for name, at in self._outputs().items():
            if "MUTED" not in output("wpctl", "get-volume", at):
                output("wpctl", "set-mute", at, "1")
                self._muted.add(name)

    def _watch(self) -> None:
        while not self._over.wait(0.2):
            self._mute()

    def end(self) -> None:
        self._over.set()
        self._thread.join()
        dark = False
        for _ in range(20):
            here = self._outputs()
            for name in self._muted & here.keys():
                output("wpctl", "set-mute", here[name], "0")
                if "MUTED" not in output("wpctl", "get-volume", here[name]):
                    self._muted.discard(name)
            if not self._muted:
                break
            # An HDMI output exists, and keeps what is set on it, only while the screen is on.
            if not dark and state().get("screenOff"):
                post("/screen/on")
                dark = True
            time.sleep(1)
        if dark:
            time.sleep(2.5)
            post("/screen/off")
        say("sound is back" if not self._muted else f"STILL MUTED: {sorted(self._muted)}")


class Placed:
    """The job's files put in place of the game's, or beside them where it has none; `end` puts the
    game's own back and takes the added ones away."""

    def __init__(self) -> None:
        self._own: list[tuple[Path, Path, str]] = []
        self._added: list[Path] = []

    def put(self, files: dict[str, str]) -> None:
        for given, ours in files.items():
            file = Path(os.path.expanduser(given))
            kept = file.with_name(file.name + ".frame-cost-own")
            if kept.exists():
                raise Stopped(f"{kept} is left over from an earlier run: look at it first")
            if file.exists():
                found = digest(file)
                shutil.copy2(file, kept)
                if digest(kept) != found:
                    raise Stopped(f"the copy of {file} is not like it")
                self._own.append((file, kept, found))
            elif file.parent.is_dir():
                self._added.append(file)
            else:
                raise Stopped(f"the game has no folder {file.parent}")
            new = file.with_name(file.name + ".frame-cost-new")
            shutil.copy2(WORK / ours, new)
            os.replace(new, file)

    def end(self) -> None:
        for file, kept, found in self._own:
            os.replace(kept, file)
            say(
                f"{file.name} is the game's own again"
                if digest(file) == found
                else f"{file} DIFFERS"
            )
        for file in self._added:
            file.unlink(missing_ok=True)
            say(f"{file.name}, which the game does not have, is gone again")


class Run:
    def __init__(self, job: dict) -> None:
        self.job = job
        self.hot_since: float | None = None
        self.gpu = Path(glob.glob("/sys/class/drm/card[0-9]/device/gpu_busy_percent")[0]).parent
        self.heat = Path(glob.glob(f"{self.gpu}/hwmon/hwmon*/temp1_input")[0])

    def degrees(self) -> float:
        return int(self.heat.read_text()) / 1000

    def cool(self) -> None:
        end = time.time() + COOLS_FOR
        while self.degrees() > COOL:
            if time.time() > end:
                raise Stopped(f"still {self.degrees():.0f} C after {COOLS_FOR} s")
            self.wait(1)
        say(f"starts at {self.degrees():.0f} C")

    def look(self) -> None:
        """Raises Stopped when the run has to give way."""
        if select.select([sys.stdin], [], [], 0)[0]:
            raise Stopped("the caller went away")
        now = state()
        if now.get("gameId") not in ("", self.job["game"]):
            raise Stopped("another game was started")
        if now.get("remotePlay"):
            raise Stopped("somebody streams")
        if not now.get("screenOff"):
            raise Stopped("somebody turned the screen on")
        degrees = self.degrees()
        if degrees < TOO_HOT:
            self.hot_since = None
        elif self.hot_since is None:
            self.hot_since = time.time()
        elif time.time() - self.hot_since > HOT_FOR:
            raise Stopped(f"too hot: {degrees:.0f} C")

    def wait(self, seconds: float) -> None:
        end = time.time() + seconds
        while time.time() < end:
            self.look()
            time.sleep(min(1, max(0, end - time.time())))

    def batches(self) -> list[dict]:
        file = WORK / "batches.jsonl"
        text = file.read_text() if file.exists() else ""
        # The game may be in the middle of writing the last line.
        return [json.loads(line) for line in text[: text.rfind("\n") + 1].splitlines()]

    def wait_draws(self, low: int, high: int, limit: float = 150) -> None:
        """Until three batches in a row draw that much: the game shows that place."""
        end = time.time() + limit
        while time.time() < end:
            last = [sum(w["draws"] for w in b["works"]) for b in self.batches()[-3:]]
            if len(last) == 3 and all(low <= draws <= high for draws in last):
                return
            self.wait(1)
        raise Stopped(f"never drew {low} to {high} a frame; last {last}")

    @staticmethod
    def boosts(watts: float) -> bool:
        """Whether that draw lasts only for the minutes a chip may exceed its lasting limit."""
        return any(
            watts > int(Path(limit).read_text()) + OVER_LASTING for limit in glob.glob(LASTING)
        )

    def settle(self, limit: float = 420) -> None:
        """Until the boost after a start is over and the clock and the draw of power hold still."""
        end = time.time() + limit
        while time.time() < end:
            last = self.batches()[-SETTLED:]
            if not self.boosts(min(b["watts"] for b in last)) and all(
                max(b[figure] for b in last) - min(b[figure] for b in last)
                < STILL * max(b[figure] for b in last)
                for figure in ("coreMhz", "watts")
            ):
                return
            self.wait(2)
        raise Stopped("the clock and the draw of power never held still")

    def picture(self, name: str) -> None:
        """The game's own frame, from the layer."""
        (WORK / "picture").write_text(name)
        for _ in range(10):
            if (WORK / f"{name}.ppm").exists():
                return
            self.wait(1)
        raise Stopped("the layer took no picture")

    def step(self, text: str) -> None:
        word, *rest = text.split()
        if word == "draws":
            self.wait_draws(int(rest[0]), int(rest[1]))
        elif word == "wait":
            self.wait(float(rest[0]))
        elif word == "key":
            Hands(running(self.job["program"])).key(rest[0])
        elif word == "click":
            Hands(running(self.job["program"])).click(int(rest[0]), int(rest[1]))
        elif word == "picture":
            self.picture(rest[0])
        elif word == "settle":
            self.settle()
        elif word == "measure":
            first = len(self.batches())
            self.wait(float(rest[0]))
            kept = self.batches()[first + 1 :]
            lines = [json.dumps(batch) + "\n" for batch in kept]
            (WORK / "measured.jsonl").write_text("".join(lines))
            say(f"measured {len(kept)} batches")
        else:
            raise Stopped(f"no such step: {text}")
        say("did", text)

    def saves(self) -> dict[str, str]:
        found = glob.glob(os.path.expanduser(self.job["saves"]), recursive=True)
        return {file: digest(Path(file)) for file in found if Path(file).is_file()}

    def go(self) -> None:
        before = state()
        if before.get("gameId") or before.get("remotePlay"):
            raise Stopped("somebody uses the device")
        settings = json.loads((HOME / ".config/opensu/settings.json").read_text())
        if not settings.get("agentAccess", True):
            raise Stopped("agents are switched off on this device")
        if running(self.job["program"]):
            raise Stopped("the game runs already")
        if not before.get("screenOff"):
            raise Stopped("the screen is on: somebody may be there")
        saves = self.saves()
        shutil.copytree(HOME / ".cache/frame-cost-job", WORK)
        (WORK / "shaders").mkdir(exist_ok=True)
        undo = []
        try:
            silence = Silence()
            undo.append(silence.end)
            placed = Placed()
            undo.append(placed.end)
            placed.put(self.job["files"])
            manifest = json.loads((WORK / "frame_cost.json").read_text())
            manifest["layer"]["library_path"] = str(WORK / "libframe_cost.so")
            manifest["layer"]["disable_environment"] = {"DISABLE_FRAME_COST": "1"}
            MANIFEST.parent.mkdir(parents=True, exist_ok=True)
            MANIFEST.write_text(json.dumps(manifest))
            undo.append(MANIFEST.unlink)
            undo.append(self.close_game)
            # A game's start lights the screen unless its dark was picked.
            post("/screen/on")
            post("/screen/off")
            self.cool()
            post("/game/launch", self.job["game"])
            for step in self.job["steps"]:
                self.step(step)
        finally:
            for number in STOPS:
                signal.signal(number, signal.SIG_IGN)
            for put_back in reversed(undo):
                try:
                    put_back()
                except Exception as error:
                    say(f"NOT PUT BACK: {put_back.__qualname__}: {error}")
            now = self.saves()
            changed = [name for name in saves | now if saves.get(name) != now.get(name)]
            say("saves are unchanged" if not changed else f"saves changed: {changed}")

    def close_game(self) -> None:
        if state().get("gameId") in ("", self.job["game"]):
            post("/game/close", self.job["game"])
        for _ in range(60):
            if not running(self.job["program"]) and state().get("gameId") != self.job["game"]:
                say("the game is closed")
                return
            time.sleep(1)
        say("THE GAME STILL RUNS")


def main() -> None:
    for number in STOPS:
        signal.signal(number, lambda *_: sys.exit("stopped by a signal"))
    try:
        Run(json.loads(sys.stdin.readline())).go()
    except Stopped as why:
        sys.exit(f"stopped: {why}")


if __name__ == "__main__":
    main()
