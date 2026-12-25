"""Asks for files as games do and answers on openSU's chooser, unattended.

A hidden openSU with a stage runs on a session bus and a home of its own, where it answers the
desktop portal as in its own session. Each request is a game of that home (the program of
tests/file_requests) that asks through SDL3 or the portal: a folder, a file with filters, several
files, a name to save under, several files to save, a cancel, a request taken back, a program that
ends while its request is up, and two requests at once. Pictures of the chooser go to OUT. Prints a
line for each; exits 1 when the program was told something else than the player chose.
"""

import argparse
import shutil
from pathlib import Path

from tools.file_requests.private_bus import PrivateBus
from tools.file_requests.scenarios import scenarios
from tools.file_requests.session import Session, private_home, with_files
from tools.screenshots.shell import HiddenShell

REPO = Path(__file__).resolve().parents[2]
BUILD = REPO / "build" / "check" / "cmake"


def _parse(argv: list[str] | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(prog="python -m tools.file_requests", description=__doc__)
    parser.add_argument("--opensu", type=Path, default=BUILD / "src" / "opensu")
    parser.add_argument(
        "--program",
        type=Path,
        default=BUILD / "tests" / "file_requests" / "file_request_program",
        help="the program that asks (default: the build tree's file_request_program)",
    )
    parser.add_argument("--out", type=Path, default=REPO / "scratch" / "portal" / "run")
    parser.add_argument(
        "--only", action="append", default=[], metavar="TITLE", help="only this game; repeatable"
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    options = _parse(argv)
    out = options.out.resolve()
    root = out / "home"
    shutil.rmtree(root, ignore_errors=True)
    failed = 0
    with PrivateBus(root / "run" / "bus") as bus:
        home = private_home(root, bus.address)
        home.prepare()
        with_files(root)
        wanted = [one for one in scenarios(root) if not options.only or one.title in options.only]
        games = {one.title: one.arguments for one in wanted}
        Session.add_games(options.opensu, home, options.program, games)
        arguments = ("--hidden", "--stage")
        with HiddenShell(options.opensu, home, out / "opensu.log", arguments=arguments) as shell:
            shell.wait_for("installed", len(games))
            session = Session(shell, options.opensu, home, options.program)
            for one in wanted:
                session.launch(one.title)
                try:
                    one.run(session, root, out)
                    session.over()
                    print(f"{one.title}: ok", flush=True)
                except RuntimeError as wrong:
                    failed += 1
                    print(f"{one.title}: {wrong}", flush=True)
                    session.picture(out / f"failed-{one.title}.png")
                    if shell.state()["inGame"]:
                        shell.post("/game/close", "")
                    session.over()
    shutil.rmtree(root)
    return 1 if failed else 0
