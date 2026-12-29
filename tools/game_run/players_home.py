"""The player's openSU as a hidden run has it: their files where they are (`apart`), without what
the run may not use."""

import json
import os
import time
from dataclasses import dataclass
from pathlib import Path

from tools.game_run.silent_sink import playing_to
from tools.game_run.store_programs import stand_in_fumarole

# The pairings, with which the run would answer other openSUs as this machine.
PAIRINGS = ("lan.json", "lan.lock")
# The run may not renew the GOG sign-in: GOG could take the player's own back.
TOKEN_SPARE_SECONDS = 600
# The id of the program `add_program` adds.
ADDED = "own:1000"


def _under(variable: str, default: str) -> Path:
    return Path(os.environ.get(variable) or Path.home() / default)


@dataclass(frozen=True)
class PlayersHome:
    """The home of a run whose own folder is `folder`; only to be made inside `run_apart`."""

    folder: Path
    # A PulseAudio sink the game plays to.
    sink: str
    # The Wine binary every Windows game runs under; None keeps the player's pick.
    runner: Path | None = None

    @property
    def _bin(self) -> Path:
        return self.folder / "bin"

    @property
    def _config(self) -> Path:
        return _under("XDG_CONFIG_HOME", ".config") / "opensu"

    @property
    def _data(self) -> Path:
        return _under("XDG_DATA_HOME", ".local/share") / "opensu"

    def environment(self) -> dict[str, str]:
        return (
            dict(os.environ)
            | {"PATH": f"{self._bin}{os.pathsep}{os.environ['PATH']}"}
            # The session's keyring lies outside the run's view.
            | {"OPENSU_SECRET_STORE": "file"}
            | playing_to(self.sink)
        )

    def runtime(self) -> Path:
        return Path(os.environ["XDG_RUNTIME_DIR"])

    def make(self, game: str, fumarole: Path | None) -> None:
        for name in PAIRINGS:
            (self._config / name).unlink(missing_ok=True)
        token = self._data / "gog-token.json"
        if game.startswith("gog:"):
            _check_token(token)
        else:
            token.unlink(missing_ok=True)
        # Only the player's own openSU may renew Epic's; its plugin starts the game without.
        (self._data / "plugin-data" / "epic" / "sign-in.json").unlink(missing_ok=True)
        self._bin.mkdir()
        stand_in_fumarole(self._bin, fumarole)

    def prepare(self) -> None:
        settings = self._config / "settings.json"
        chosen = json.loads(settings.read_text()) if settings.is_file() else {}
        chosen.setdefault("integrations", {})["lan"] = False
        if self.runner is not None:
            chosen |= {"wineRunner": str(self.runner), "wineRunnerPins": {}}
        settings.parent.mkdir(parents=True, exist_ok=True)
        settings.write_text(json.dumps(chosen))

    def add_program(self, product: str) -> None:
        """The main program of the GOG game `product` as an own game in the shared prefix."""
        installs = json.loads((self._data / "gog-installs.json").read_text())
        folder = Path(installs[product]["path"])
        info = json.loads((folder / f"goggame-{product}.info").read_text(encoding="utf-8-sig"))
        task = next(task for task in info["playTasks"] if task.get("isPrimary"))
        program = folder / task["path"].replace("\\", "/")
        kind, own = ADDED.split(":")
        game = {"id": own, "title": info["name"], "file": str(program), "origin": "file"}
        game["workingDirectory"] = str(program.parent)
        listed = {"next": int(own) + 1, "games": [game]}
        (self._data / "own-games.json").write_text(json.dumps(listed))
        prefixes = self._data / "wine-prefixes"
        prefixes.mkdir(exist_ok=True)
        (prefixes / f"{kind}-{own}").symlink_to(self._data / "wine-prefix")


def _check_token(token: Path) -> None:
    if not token.is_file():
        return
    left = json.loads(token.read_text()).get("expires_at", 0) - time.time()
    if left < TOKEN_SPARE_SECONDS:
        raise SystemExit(
            "the saved GOG sign-in is about to be renewed, which only the player's own openSU "
            "may do; run again after it listed the library, or with --no-gog"
        )
