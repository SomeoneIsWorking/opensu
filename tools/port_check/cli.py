"""Plays openSU's side against a fan port that has the port SDK.

Starts the port, a window included, and ends it again. Without --set, --saves and --set-mods
nothing of the port is changed: it is greeted, asked for its options and what can be saved, and
asked for things it has to refuse. --set gives every option another value and then its own back,
and starts the port twice more to see that a change is kept. --saves makes a quick save, which
replaces the one that is there, loads it and undoes the load. --suspend has it suspend itself and
starts it once more to go on from there. --online hosts an online game until
there is a code for a friend, looks for the files it shares, leaves it, and gives the port a code
that is none. --mods reads the file X-OpenSU-Mods names and names the mods that lie where it says.
--set-mods turns the port's first mod over and back. Prints a line for each part; exits 1 at the
first fault.
"""

import argparse
from pathlib import Path

from tools.port_check.checks import Trying, check
from tools.port_check.mods import check_mods
from tools.port_check.started_port import BrokenPort, StartedPort


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python -m tools.port_check", description=__doc__)
    parser.add_argument("--set", action="store_true", help="change every option and change it back")
    parser.add_argument("--saves", action="store_true", help="make, load and undo a quick save")
    parser.add_argument("--suspend", action="store_true", help="suspend it and go on from there")
    parser.add_argument("--online", action="store_true", help="host an online game and leave it")
    parser.add_argument("--mods", type=Path, metavar="FILE", help="how it takes mods")
    parser.add_argument("--set-mods", action="store_true", help="turn a mod over and back")
    parser.add_argument("--timeout", type=float, default=30, help="seconds for each request")
    parser.add_argument("command", nargs="+", help="the port and its arguments, after --")
    options = parser.parse_args(argv)
    started: list[StartedPort] = []

    def start(changes: list[dict], resumes: bool = False) -> StartedPort:
        started.append(StartedPort(options.command, options.timeout, changes, resumes))
        return started[-1]

    try:
        if options.mods:
            check_mods(options.mods, Path(options.command[0]).resolve().parent, print)
        trying = Trying(
            options.set, options.saves, options.online, options.set_mods, options.suspend
        )
        check(start, trying, print)
    except BrokenPort as fault:
        print(f"FAULT: {fault}")
        return 1
    finally:
        for port in started:
            port.close()
    return 0
