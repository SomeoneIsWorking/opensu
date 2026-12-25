"""Runs an openSU program plugin through the plugin contract, as openSU would talk to it.

Without --install nothing is changed: the plugin is greeted, asked something it cannot know, and
asked for its games. With --install GAME that game is installed (cancelled once first), its launch
read but not started, and uninstalled again. While it installs, a second run of the plugin is asked
for its games, as openSU runs the plugin for each thing it asks. Questions are answered with their
first choice, and with --file where a file is asked for. Prints a line for
each part; exits 1 at the first fault.
"""

import argparse
from pathlib import Path

from tools.plugin_check.checks import check
from tools.plugin_check.contract import Contract
from tools.plugin_check.conversation import BrokenPlugin, Conversation


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python -m tools.plugin_check", description=__doc__)
    parser.add_argument("--install", metavar="GAME", help="the id of a game to install and remove")
    parser.add_argument("--file", type=Path, help="the answer to a question for a file")
    parser.add_argument("--timeout", type=float, default=30, help="seconds for each request")
    parser.add_argument("command", nargs="+", help="the plugin and its arguments, after --")
    options = parser.parse_args(argv)
    contract = Contract()
    runs: list[Conversation] = []

    def start() -> Conversation:
        runs.append(Conversation(options.command, contract, options.timeout))
        return runs[-1]

    try:
        check(start, options.install, options.file, print)
        print("ends when its stdin closes")
    except BrokenPlugin as fault:
        print(f"FAULT: {fault}")
        return 1
    finally:
        for run in runs:
            run.close()
    return 0
