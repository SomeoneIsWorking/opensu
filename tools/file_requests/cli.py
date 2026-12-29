"""Asks for files as games do and answers on openSU's chooser, unattended.

A hidden openSU with a stage runs on a session bus and a home of its own, where it answers the
desktop portal as in its own session; with --desktop it answers its games as on a desktop, whose
portal runs beside it with nobody behind its file dialog. Each request is a game of that home (the
program of tests/file_requests) that asks through SDL3 or the portal: a folder, a file with filters,
several files, a name to save under, several files to save, a cancel, a request taken back, a
program that ends while its request is up, and two requests at once. With --wine the games are
Windows ones instead: every kind of Windows dialog from a 32 and a 64 bit program
(tests/file_requests/windows), and the times Wine's own dialog is to show. Pictures of the chooser
go to OUT. Prints a line for each; exits 1 when the program was told something else than the player
chose.
"""

import argparse
import contextlib
import shlex
import shutil
from pathlib import Path

from tools.file_requests.desktop_portal import DesktopPortal
from tools.file_requests.private_bus import PrivateBus
from tools.file_requests.scenarios import Scenario, scenarios
from tools.file_requests.session import PrivateHome, Session, private_home, with_files
from tools.file_requests.windows_program import WindowsProgram
from tools.file_requests.windows_scenarios import windows_scenarios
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
    parser.add_argument(
        "--desktop", action="store_true", help="answer as on a desktop, not as in openSU's session"
    )
    parser.add_argument("--wine", type=Path, help="openSU's Wine, to run the Windows games with")
    parser.add_argument(
        "--mingw", type=Path, help="the llvm-mingw folder that builds the Windows program"
    )
    parser.add_argument("--out", type=Path, default=REPO / "scratch" / "portal" / "run")
    parser.add_argument(
        "--only", action="append", default=[], metavar="TITLE", help="only this game; repeatable"
    )
    options = parser.parse_args(argv)
    if (options.wine is None) != (options.mingw is None):
        parser.error("--wine and --mingw go together")
    return options


def _wanted(
    options: argparse.Namespace, root: Path, windows: WindowsProgram | None
) -> list[Scenario]:
    every = scenarios(root) if windows is None else windows_scenarios(root, windows)
    return [one for one in every if not options.only or one.title in options.only]


def _run(options: argparse.Namespace, home: PrivateHome, out: Path, wanted: list[Scenario]) -> int:
    """Plays each of `wanted`; how many failed."""
    root = home.home
    program = [str(options.program), "--window"]
    games = {one.title: one.command or shlex.join([*program, *one.arguments]) for one in wanted}
    Session.add_games(options.opensu, home, games)
    failed = 0
    arguments = ("--hidden", "--stage")
    with HiddenShell(options.opensu, home, out / "opensu.log", arguments=arguments) as shell:
        shell.wait_for("installed", len(games))
        session = Session(shell, home)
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
    return failed


def main(argv: list[str] | None = None) -> int:
    options = _parse(argv)
    out = options.out.resolve()
    root = out / "home"
    shutil.rmtree(root, ignore_errors=True)
    windows = (
        WindowsProgram.build(REPO, options.mingw, options.wine, out / "windows")
        if options.wine
        else None
    )
    with (
        PrivateBus(root / "run" / "bus") as bus,
        DesktopPortal(root, bus.address) if options.desktop else contextlib.nullcontext(),
    ):
        home = private_home(root, bus.address, "desktop" if options.desktop else "session")
        home.prepare()
        with_files(root)
        if windows is not None:
            windows.prepare(home)
        try:
            failed = _run(options, home, out, _wanted(options, root, windows))
        finally:
            if windows is not None:
                windows.end(home)
    shutil.rmtree(root)
    return 1 if failed else 0
