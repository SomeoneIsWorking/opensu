"""Run one library game hidden and capture its screen.

openSU --hidden runs on the player's own home as the only client of a headless Gamescope, so
the game it launches shows there and nothing reaches the desktop. The game is launched through the
control channel as the player's Play would and given WAIT seconds from its first window; then
Gamescope's composited screen is captured to OUT and the game closed. Prints the run's launch lines,
the time from the launch to the first window and the screenshot's path; exits 1 when the game is
over before the capture.

The game's sound goes to a sink nobody hears; how loud it was is printed.

With --copy, openSU runs on a copy of the player's config, Wine prefixes and GOG games instead
(scratch/game-run/home-<pid>, removed when the run ends), which holds no Steam sign-in. An epic:
game is copied too and starts offline, without the Epic sign-in. Each --runner is a run of its own,
all in the one copy, so the times of two runners in the same prefix compare:
--runner A --runner B --runner A --runner B.
"""

import argparse
import contextlib
import os
import re
import shutil
import time
import urllib.error
from collections.abc import Iterator
from dataclasses import dataclass, replace
from http import HTTPStatus
from pathlib import Path

from tools.game_run.copied_fumarole import installed_program
from tools.game_run.copied_home import ADDED, CopiedHome
from tools.game_run.silent_sink import loudness, playing_to, recorded, silent_sink
from tools.game_run.test_pad import CONTROLS, TestPad
from tools.screenshots.shell import HeadlessGamescope, HiddenShell, Home, RealHome

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "scratch" / "game-run"
# A cold Wine on a busy machine takes this long to show a game.
WINDOW_SECONDS = 180.0
LAUNCH_LINE = re.compile(r"\[(launch|wine)\]")


def _timed_key(text: str) -> tuple[float, str]:
    key, _, seconds = text.rpartition("@")
    if not key:
        raise argparse.ArgumentTypeError(f"{text!r} is not KEY@SECONDS")
    return float(seconds), key


def _timed_control(text: str) -> tuple[float, str]:
    seconds, control = _timed_key(text)
    name, _, held = control.partition(":")
    if name not in CONTROLS or not (held or "0").replace(".", "", 1).isdigit():
        raise argparse.ArgumentTypeError(f"{control!r} is none of {', '.join(CONTROLS)}")
    return seconds, control


def _parse(argv: list[str] | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(prog="python -m tools.game_run", description=__doc__)
    parser.add_argument("game", help="the game's id, as /state's gameId names it (steam:3330)")
    parser.add_argument(
        "--opensu",
        type=Path,
        default=Path.home() / ".local" / "bin" / "opensu",
        help="the openSU executable (default: the installed one, beside its Gamescope)",
    )
    parser.add_argument(
        "--wait", type=float, default=30.0, help="seconds from the first window to the capture"
    )
    parser.add_argument(
        "--key",
        type=_timed_key,
        action="append",
        default=[],
        metavar="KEY@SECONDS",
        help="tap an X keysym that long after the game's first window (Return@3); repeatable",
    )
    parser.add_argument(
        "--pad",
        type=_timed_control,
        action="append",
        default=[],
        metavar="CONTROL[:HELD]@SECONDS",
        help="press a control of a virtual Xbox 360 pad, for HELD seconds or a tap: "
        f"{', '.join(CONTROLS)}; repeatable",
    )
    parser.add_argument(
        "--shot",
        type=float,
        action="append",
        default=[],
        metavar="SECONDS",
        help="also capture that long after the first window, to <out>-<SECONDS>s.png; repeatable",
    )
    parser.add_argument(
        "--out",
        type=Path,
        help="the PNG (default: scratch/game-run/<id>.png); "
        "with several runners, -1, -2 ... goes before its extension",
    )
    parser.add_argument(
        "--copy", action="store_true", help="run on a copy of the player's config and prefixes"
    )
    parser.add_argument(
        "--runner",
        type=Path,
        action="append",
        default=[],
        help="with --copy, the Wine binary every Windows game runs under; one run for each",
    )
    parser.add_argument(
        "--no-gog",
        action="store_true",
        help="with --copy, run a GOG game's program as an added .exe in a copy of the shared "
        "prefix, which needs no GOG sign-in",
    )
    parser.add_argument(
        "--fumarole",
        type=Path,
        help="with --copy and a steam: game, the fumarole that runs it (default: the one on PATH)",
    )
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    args = parser.parse_args(argv)
    if args.runner and not args.copy:
        parser.error("--runner needs --copy: it would change the player's own pick")
    if args.no_gog and not (args.copy and args.game.startswith("gog:")):
        parser.error("--no-gog needs --copy and a gog: game")
    if args.fumarole and not (args.copy and args.game.startswith("steam:")):
        parser.error("--fumarole needs --copy and a steam: game")
    for runner in args.runner:
        if not runner.is_file():
            parser.error(f"no Wine binary at {runner}")
    return args


@dataclass(frozen=True)
class SilentHome(RealHome):
    """The player's own home, with every sound sent to `sink`."""

    sink: str

    def environment(self) -> dict[str, str]:
        return super().environment() | playing_to(self.sink)


@contextlib.contextmanager
def _copied_home(
    added: str, steam_apps: tuple[str, ...], fumarole: Path | None, epic_app: str
) -> Iterator[CopiedHome]:
    """A copy that goes with the run, as it holds the player's sign-ins."""
    copy = CopiedHome(
        WORK / f"home-{os.getpid()}",
        added=added,
        steam_apps=steam_apps,
        fumarole=fumarole,
        epic_app=epic_app,
    )
    with silent_sink() as sink:
        try:
            copy.make()
            yield replace(copy, sink=sink)
        finally:
            shutil.rmtree(copy.root, ignore_errors=True)


def _launch(shell: HiddenShell, game: str, timeout: float = 60.0) -> float:
    """Launches `game` once its store listed it; when it was launched (`time.monotonic`)."""
    deadline = time.monotonic() + timeout
    while True:
        started = time.monotonic()
        try:
            shell.post("/game/launch", game)
            return started
        except urllib.error.HTTPError as refused:
            if refused.code != HTTPStatus.NOT_FOUND or started > deadline:
                raise
        time.sleep(0.2)


def _last(shell: HiddenShell, game: str, until: float) -> bool:
    """Whether `game` still runs at `until` (`time.monotonic`); returns at once when it ends."""
    while running := shell.state().get("gameId") == game:
        left = until - time.monotonic()
        if left <= 0:
            break
        time.sleep(min(left, 1.0))
    return running


def _play(args: argparse.Namespace, home: Home, out: Path) -> bool:
    """One run; whether the game still ran when its screen was captured."""
    log = out.with_suffix(".log")
    nested = HeadlessGamescope.beside(args.opensu, args.width, args.height)
    print(f"load {os.getloadavg()[0]:.1f}")
    with (
        TestPad() if args.pad else contextlib.nullcontext() as pad,
        HiddenShell(args.opensu, home, log, nested=nested) as shell,
    ):
        started = _launch(shell, args.game)
        shell.wait_for("gameId", args.game, timeout=60.0)
        shown = shell.wait_window(WINDOW_SECONDS)
        print(f"{shown[1]} shown after {shown[0] - started:.1f} s" if shown else "no window")
        opened = shown[0] if shown else time.monotonic()
        acts = [(seconds, shell.press_in_game, key) for seconds, key in args.key]
        if pad is not None:
            acts += [(seconds, pad.press, control) for seconds, control in args.pad]
        acts += [
            (seconds, shell.screenshot, out.with_stem(f"{out.stem}-{seconds:g}s"))
            for seconds in args.shot
        ]
        for seconds, act, what in sorted(acts, key=lambda each: each[0]):
            if not _last(shell, args.game, opened + seconds):
                break
            act(what)
        running = _last(shell, args.game, opened + args.wait)
        if running:
            shell.screenshot(out)
            shell.post("/game/close", args.game)
            shell.wait_until(lambda state: not state.get("gameId"), "the game closed", 60.0)
        else:
            print(f"it ended by itself after {time.monotonic() - started:.0f} s")
    for line in log.read_text(errors="replace").splitlines():
        if LAUNCH_LINE.search(line):
            print(line)
    print(out if running else f"{args.game} was over before the capture; see {log}")
    return running


def _play_in_own_home(args: argparse.Namespace, out: Path) -> bool:
    """The run on the player's own home; whether the game lasted in it."""
    sound = out.with_suffix(".s16")
    with silent_sink() as sink, recorded(sink, sound):
        lasted = _play(args, SilentHome(sink), out)
    print(f"sound: {loudness(sound)}", flush=True)
    return lasted


def _play_in_copy(args: argparse.Namespace, out: Path) -> bool:
    """A run for each runner in one copied home; whether the game lasted in all of them."""
    lasted = True
    added = args.game.removeprefix("gog:") if args.no_gog else ""
    if added:
        args.game = ADDED
    app = args.game.removeprefix("steam:") if args.game.startswith("steam:") else ""
    fumarole = (args.fumarole or installed_program()) if app else None
    epic = args.game.removeprefix("epic:") if args.game.startswith("epic:") else ""
    with _copied_home(added, (app,) if app else (), fumarole, epic) as home:
        for number, runner in enumerate(args.runner or [None], 1):
            shot = out.with_stem(f"{out.stem}-{number}") if len(args.runner) > 1 else out
            print(f"-- {runner or 'the runner of the settings'}")
            sound = shot.with_suffix(".s16")
            with recorded(home.sink, sound):
                picked = runner.absolute() if runner else None
                lasted &= _play(args, replace(home, runner=picked), shot)
            print(f"sound: {loudness(sound)}", flush=True)
    return lasted


def main(argv: list[str] | None = None) -> int:
    args = _parse(argv)
    if not args.opensu.is_file():
        raise SystemExit(f"no openSU executable at {args.opensu}; install it or pass --opensu")
    out = args.out or WORK / f"{args.game.replace(':', '-')}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    lasted = _play_in_copy(args, out) if args.copy else _play_in_own_home(args, out)
    return 0 if lasted else 1
