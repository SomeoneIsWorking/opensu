"""Run one library game hidden and capture its screen.

openSU --hidden runs as the only client of a headless Gamescope, so the game it launches shows
there and nothing reaches the desktop. The game is launched through the control channel as the
player's Play would and given WAIT seconds from its first window; then Gamescope's composited
screen is captured to OUT and the game closed. Prints the run's launch lines, the time from the
launch to the first window and the screenshot's path; exits 1 when the game is over before the
capture.

The game's sound goes to a sink nobody hears; how loud it was is printed.

Games, Wine prefixes, settings and saves are the player's own, read where they are and never copied:
what the run writes lands in scratch/game-run/run-<pid> instead, removed when the run ends. So the
run changes nothing of the player's, and it does not reach a running Steam. It holds no sign-in from
the keyring, and an Epic game starts offline. Each --runner is a run of its own, all in one view, so
the times of two runners in the same prefix compare: --runner A --runner B --runner A --runner B.

Where the machine has a queue for heavy work (build_turn.py, on the PATH or in ~/agents), the run
waits there for its turn as a game that needs MEMORY; a run already in a turn starts at once.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.error
from dataclasses import replace
from http import HTTPStatus
from pathlib import Path

from tools.game_run.apart import run_apart
from tools.game_run.players_home import ADDED, PlayersHome
from tools.game_run.silent_sink import loudness, recorded, silent_sink
from tools.screenshots.shell import HeadlessGamescope, HiddenShell, Home

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "scratch" / "game-run"
# A cold Wine on a busy machine takes this long to show a game.
WINDOW_SECONDS = 180.0
QUEUE = "build_turn.py"
# The queue sets this in what it runs.
IN_TURN = "BUILD_TURN"
LAUNCH_LINE = re.compile(r"\[(launch|wine)\]")


def _timed_key(text: str) -> tuple[float, str]:
    key, _, seconds = text.rpartition("@")
    if not key:
        raise argparse.ArgumentTypeError(f"{text!r} is not KEY@SECONDS")
    return float(seconds), key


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
        "--shot",
        type=float,
        action="append",
        default=[],
        metavar="SECONDS",
        help="also capture that long after the first window, to <out>-<SECONDS>s.png; repeatable",
    )
    parser.add_argument(
        "--key",
        type=_timed_key,
        action="append",
        default=[],
        metavar="KEY@SECONDS",
        help="tap an X keysym on the run's own hidden screen that long after the game's first "
        "window (Return@3); repeatable",
    )
    parser.add_argument(
        "--out",
        type=Path,
        help="the PNG (default: scratch/game-run/<id>.png); "
        "with several runners, -1, -2 ... goes before its extension",
    )
    parser.add_argument(
        "--runner",
        type=Path,
        action="append",
        default=[],
        help="the Wine binary every Windows game runs under; one run for each",
    )
    parser.add_argument(
        "--no-gog",
        action="store_true",
        help="run a GOG game's program as an added .exe in the shared prefix, which needs no GOG "
        "sign-in",
    )
    parser.add_argument(
        "--fumarole",
        type=Path,
        help="the fumarole that runs a steam: game (default: the one on PATH)",
    )
    parser.add_argument(
        "--memory",
        type=int,
        required=True,
        metavar="MB",
        help="what the game needs with openSU and Wine, which has to be free before it starts",
    )
    parser.add_argument("--jobs", type=int, default=2, help="the cores the game keeps busy")
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    args = parser.parse_args(argv)
    if args.no_gog and not args.game.startswith("gog:"):
        parser.error("--no-gog needs a gog: game")
    if args.fumarole and not args.game.startswith("steam:"):
        parser.error("--fumarole needs a steam: game")
    for runner in args.runner:
        if not runner.is_file():
            parser.error(f"no Wine binary at {runner}")
    return args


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
    with HiddenShell(args.opensu, home, log, nested=nested) as shell:
        started = _launch(shell, args.game)
        shell.wait_for("gameId", args.game, timeout=60.0)
        shown = shell.wait_window(WINDOW_SECONDS)
        print(f"{shown[1]} shown after {shown[0] - started:.1f} s" if shown else "no window")
        opened = shown[0] if shown else time.monotonic()
        acts = [(seconds, shell.press_in_game, key) for seconds, key in args.key]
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


def _play_all(args: argparse.Namespace, out: Path, folder: Path) -> int:
    """A run for each runner in one view; 0 when the game lasted in all of them."""
    lasted = True
    with silent_sink() as sink:
        home = PlayersHome(folder, sink)
        if args.no_gog:
            home.add_program(args.game.removeprefix("gog:"))
            args.game = ADDED
        home.make(args.game, args.fumarole)
        for number, runner in enumerate(args.runner or [None], 1):
            shot = out.with_stem(f"{out.stem}-{number}") if len(args.runner) > 1 else out
            print(f"-- {runner or 'the runner of the settings'}")
            sound = shot.with_suffix(".s16")
            with recorded(sink, sound):
                picked = runner.absolute() if runner else None
                lasted &= _play(args, replace(home, runner=picked), shot)
            print(f"sound: {loudness(sound)}", flush=True)
    return 0 if lasted else 1


def _in_turn(args: argparse.Namespace, argv: list[str]) -> int | None:
    """The status of this same run in a turn of the machine's queue; None when it is to run now."""
    places = os.pathsep.join([os.environ.get("PATH", ""), str(Path.home() / "agents")])
    queue = shutil.which(QUEUE, path=places)
    if IN_TURN in os.environ or queue is None:
        return None
    turn = ["--game", "--jobs", str(args.jobs), "--memory", str(args.memory), "opensu"]
    again = [sys.executable, "-m", "tools.game_run", *argv]
    return subprocess.run([sys.executable, queue, *turn, *again], check=False).returncode


def main(argv: list[str] | None = None) -> int:
    args = _parse(argv)
    if sys.platform != "linux":
        raise SystemExit("tools.game_run needs Linux: its mount namespaces and Gamescope")
    if not args.opensu.is_file():
        raise SystemExit(f"no openSU executable at {args.opensu}; install it or pass --opensu")
    out = args.out or WORK / f"{args.game.replace(':', '-')}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    status = _in_turn(args, sys.argv[1:] if argv is None else argv)
    if status is not None:
        return status
    return run_apart(WORK, [out.parent], lambda folder: _play_all(args, out, folder))
