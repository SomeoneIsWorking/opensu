"""Run one library game hidden and capture its screen.

Painted Wall --hidden runs on the player's own home as the only client of a headless Gamescope, so
the game it launches shows there and nothing reaches the desktop. The game is launched through the
control channel as the player's Play would, given WAIT seconds, captured from Gamescope's
composited screen to OUT, then closed. Prints the run's launch lines and the screenshot's path;
exits 1 when the game is over before the capture.
"""

import argparse
import re
import time
from pathlib import Path

from tools.screenshots.shell import HeadlessGamescope, HiddenShell, RealHome

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "scratch" / "game-run"
LAUNCH_LINE = re.compile(r"\[(launch|wine)\]")


def _parse(argv: list[str] | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(prog="python -m tools.game_run", description=__doc__)
    parser.add_argument("game", help="the game's id, as /state's gameId names it (steam:3330)")
    parser.add_argument(
        "--paintedwall",
        type=Path,
        default=Path.home() / ".local" / "bin" / "paintedwall",
        help="the Painted Wall executable (default: the installed one, beside its Gamescope)",
    )
    parser.add_argument("--wait", type=float, default=30.0, help="seconds before the capture")
    parser.add_argument("--out", type=Path, help="the PNG (default: scratch/game-run/<id>.png)")
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = _parse(argv)
    if not args.paintedwall.is_file():
        raise SystemExit(
            f"no Painted Wall executable at {args.paintedwall}; install it or pass --paintedwall"
        )
    name = args.game.replace(":", "-")
    out = args.out or WORK / f"{name}.png"
    log = WORK / f"{name}.log"
    nested = HeadlessGamescope.beside(args.paintedwall, args.width, args.height)
    with HiddenShell(args.paintedwall, RealHome(), log, nested=nested) as shell:
        shell.wait_until(lambda state: int(state.get("games", 0)) > 0, "the library", 60.0)
        shell.post("/game/launch", args.game)
        shell.wait_for("gameId", args.game, timeout=60.0)
        time.sleep(args.wait)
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
