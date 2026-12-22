"""Run one library game hidden and capture its screen.

openSU --hidden runs on the player's own home as the only client of a headless Gamescope, so
the game it launches shows there and nothing reaches the desktop. The game is launched through the
control channel as the player's Play would and given WAIT seconds from its first window; then
Gamescope's composited screen is captured to OUT and the game closed. Prints the run's launch lines,
the time from the launch to the first window and the screenshot's path; exits 1 when the game is
over before the capture.

With --copy, openSU runs on a copy of the player's config, Wine prefixes and GOG games instead
(scratch/game-run/home, made anew each run), and the game's sound goes to a sink nobody hears.
"""

import argparse
import contextlib
import re
import time
import urllib.error
from http import HTTPStatus
from pathlib import Path

from tools.game_run.copied_home import CopiedHome
from tools.game_run.silent_sink import silent_sink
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
    parser.add_argument("--out", type=Path, help="the PNG (default: scratch/game-run/<id>.png)")
    parser.add_argument(
        "--copy", action="store_true", help="run on a copy of the player's config and prefixes"
    )
    parser.add_argument(
        "--runner", type=Path, help="with --copy, the Wine binary every Windows game runs under"
    )
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    args = parser.parse_args(argv)
    if args.runner is not None and not args.copy:
        parser.error("--runner needs --copy: it would change the player's own pick")
    if args.runner is not None and not args.runner.is_file():
        parser.error(f"no Wine binary at {args.runner}")
    return args


def _home(args: argparse.Namespace, sink: str) -> Home:
    if not args.copy:
        return RealHome()
    return CopiedHome(WORK / "home", args.runner.resolve() if args.runner else None, sink)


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


def main(argv: list[str] | None = None) -> int:
    args = _parse(argv)
    if not args.opensu.is_file():
        raise SystemExit(f"no openSU executable at {args.opensu}; install it or pass --opensu")
    name = args.game.replace(":", "-")
    out = args.out or WORK / f"{name}.png"
    log = WORK / f"{name}.log"
    nested = HeadlessGamescope.beside(args.opensu, args.width, args.height)
    quiet = silent_sink() if args.copy else contextlib.nullcontext("")
    with (
        quiet as sink,
        HiddenShell(args.opensu, _home(args, sink), log, nested=nested) as shell,
    ):
        started = _launch(shell, args.game)
        shell.wait_for("gameId", args.game, timeout=60.0)
        shown = shell.wait_window(WINDOW_SECONDS)
        print(f"{shown[1]} shown after {shown[0] - started:.1f} s" if shown else "no window")
        opened = shown[0] if shown else time.monotonic()
        for seconds, key in sorted(args.key):
            time.sleep(max(0.0, opened + seconds - time.monotonic()))
            shell.press_in_game(key)
        time.sleep(max(0.0, opened + args.wait - time.monotonic()))
        running = shell.state().get("gameId") == args.game
        if running:
            shell.screenshot(out)
            shell.post("/game/close", args.game)
            shell.wait_until(lambda state: not state.get("gameId"), "the game closed", 60.0)
    for line in log.read_text(errors="replace").splitlines():
        if LAUNCH_LINE.search(line):
            print(line)
    if not running:
        print(f"{args.game} was over before the capture; see {log}")
        return 1
    print(out)
    return 0
