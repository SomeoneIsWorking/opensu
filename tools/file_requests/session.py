"""One hidden openSU on a bus and a home of its own, whose games are the program that asks for
files (tests/file_requests)."""

import json
import os
import shlex
import subprocess
import time
import urllib.error
import urllib.request
from collections.abc import Callable
from dataclasses import dataclass, replace
from pathlib import Path
from typing import Any

from tools.screenshots.shell import HiddenShell, Profile

NOTHING_ON = {
    "integrations": {
        "steam": False,
        "epic": False,
        "gog": False,
        "emulators": False,
        "plugins": False,
    }
}
WAIT_SECONDS = 30.0


@dataclass(frozen=True)
class PrivateHome(Profile):
    """A throwaway home whose openSU answers what programs ask for, on the bus at `bus`."""

    bus: str = ""
    # What openSU answers as: "session" or "desktop".
    answers_as: str = "session"

    def environment(self) -> dict[str, str]:
        return super().environment() | {
            "DBUS_SESSION_BUS_ADDRESS": self.bus,
            "OPENSU_FILE_REQUESTS": self.answers_as,
            "OPENSU_SECRET_STORE": "file",
            # The stage's picture comes through the PipeWire that runs.
            "PIPEWIRE_RUNTIME_DIR": os.environ["XDG_RUNTIME_DIR"],
        }

    def prepare(self) -> None:
        super().prepare()
        (self.home / ".config" / "opensu" / "settings.json").write_text(json.dumps(NOTHING_ON))


def with_files(home: Path) -> None:
    """The player's files the pickers show."""
    for name in (
        "Documents/letter.txt",
        "Documents/notes.txt",
        "Pictures/beach.png",
        "Pictures/Mountain.PNG",
        "Pictures/list.txt",
        "Pictures/old/first.png",
        "Games/Kart World/track.dat",
        "Games/Ocean Quest/world.dat",
        "Music/theme.ogg",
    ):
        path = home / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(name)


class Session:
    """The running shell and the games asking in it."""

    def __init__(self, shell: HiddenShell, home: PrivateHome):
        self._shell = shell
        self._home = home

    @property
    def shell(self) -> HiddenShell:
        return self._shell

    @staticmethod
    def add_games(executable: Path, home: PrivateHome, games: dict[str, str]) -> None:
        """Adds a game for each of `games`: its title and the shell command that is the game."""
        for title, command in games.items():
            folder = home.home / "Games" / title
            folder.mkdir(parents=True, exist_ok=True)
            script = folder / "start.sh"
            answers = answers_of(home, title)
            errors = answers.with_suffix(".log")
            script.write_text(
                f"#!/bin/sh\nexec {command} > {shlex.quote(str(answers))}"
                f" 2> {shlex.quote(str(errors))}\n"
            )
            script.chmod(0o755)
            subprocess.run(
                [str(executable), "games", "add", str(script), "--title", title],
                env=home.environment(),
                check=True,
                capture_output=True,
            )

    def request(self) -> dict[str, Any]:
        with urllib.request.urlopen(self._shell.url + "/files/request", timeout=30) as answer:
            return json.loads(answer.read())

    def step(self, **change: str) -> None:
        """One step on the chooser, as the probe takes it."""
        try:
            self._shell.post("/files/request", json.dumps(change))
        except urllib.error.HTTPError as refused:
            raise RuntimeError(f"{change}: {refused.read().decode()}") from refused

    def launch(self, title: str) -> None:
        answers_of(self._home, title).unlink(missing_ok=True)
        self._shell.post("/game/launch", title)

    def wait(self, holds: Callable[[dict[str, Any]], bool], what: str) -> dict[str, Any]:
        """The chooser's state once `holds`."""
        deadline = time.monotonic() + WAIT_SECONDS
        while time.monotonic() < deadline:
            state = self.request()
            if holds(state):
                return state
            time.sleep(0.05)
        raise RuntimeError(f"the chooser never showed {what}: {self.request()}")

    def asked(self) -> dict[str, Any]:
        """The chooser over the running game."""
        self._shell.wait_for("inGame", True)
        return self.wait(lambda state: state["shown"], "a request")

    def gone(self) -> None:
        self.wait(lambda state: not state["shown"], "nothing")

    def answers(self, title: str, count: int = 1) -> list[dict[str, Any]]:
        """What the program printed, once it got `count` answers."""
        file = answers_of(self._home, title)
        deadline = time.monotonic() + WAIT_SECONDS
        while time.monotonic() < deadline:
            lines = file.read_text().splitlines() if file.exists() else []
            if len(lines) >= count:
                return [json.loads(line) for line in lines]
            time.sleep(0.05)
        raise RuntimeError(f"{title} got no answer; see {file}")

    def over(self) -> None:
        self._shell.wait_for("inGame", False)

    def picture(self, path: Path) -> None:
        # Past the word that the last game closed, and the card's entrance.
        self._shell.wait_for("toast", "")
        time.sleep(0.6)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(self._shell.frame())


def answers_of(home: Profile, title: str) -> Path:
    return home.home / "answers" / f"{title}.jsonl"


def private_home(root: Path, bus: str, answers_as: str = "session") -> PrivateHome:
    home = PrivateHome(home=root, steam_root=root / "no-steam", rom_root=root / "no-roms")
    (root / "answers").mkdir(parents=True, exist_ok=True)
    return replace(home, bus=bus, answers_as=answers_as)
