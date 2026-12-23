"""A copy of the player's openSU for one run, so nothing in the run changes the player's own."""

import json
import os
import shutil
import time
from dataclasses import dataclass
from pathlib import Path

from tools.game_run.copied_fumarole import CopiedFumarole
from tools.game_run.copied_legendary import CopiedLegendary, installed_program
from tools.game_run.copied_tree import copy_tree
from tools.game_run.silent_sink import playing_to

# Left out: the pairings, with which the run would answer other openSUs as this machine.
LEFT_OUT = ("lan.json", "lan.lock")
# Copied from the data directory with links and times kept; the rest is not needed to launch.
COPIED = ("own-games.json", "wine/umu-database.json")
PREFIXES = ("wine-prefix", "wine-prefixes")
GOG = ("gog-installs.json", "gog-token.json")
# Large and only read, so linked to the player's.
LINKED = ("wine/runners", "wine/umu-launcher")
# umu writes a lock and its version file here, so it is copied, sharing its blocks where it can;
# each runtime's `var` is left out, whole runtimes laid out for earlier starts.
UMU = "wine/umu"
UMU_SCRATCH = "var"
# The copy may not refresh the GOG sign-in: GOG could take the player's own back.
TOKEN_SPARE_SECONDS = 600
# The id of the program `CopiedHome.added` adds.
ADDED = "own:1000"


@dataclass(frozen=True)
class CopiedHome:
    """A copy of openSU's config and data under `root`, made by `make`; `prepare` picks the runner
    for the next start."""

    root: Path
    # The Wine binary the copy's settings pick; None keeps the player's pick.
    runner: Path | None = None
    # A PulseAudio sink the game plays to.
    sink: str = ""
    # The GOG product whose program is added to the copy as an own game, `ADDED`, in a copy of the
    # shared prefix; the copy then needs no GOG sign-in and gets none.
    added: str = ""
    # The Steam games of fumarole's in the copy, which then gets no GOG sign-in, and the fumarole
    # that runs them.
    steam_apps: tuple[str, ...] = ()
    fumarole: Path | None = None
    # The Epic game of legendary's in the copy, which then gets no GOG sign-in.
    epic_app: str = ""

    def _legendary(self) -> CopiedLegendary | None:
        if not self.epic_app:
            return None
        config = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
        return CopiedLegendary(
            self.root / "data/legendary",
            self.root / "config/legendary",
            config / "legendary",
            installed_program(),
        )

    def _fumarole(self) -> CopiedFumarole | None:
        if self.fumarole is None:
            return None
        share = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share")
        return CopiedFumarole(self.root / "data/fumarole", share / "fumarole", self.fumarole)

    def environment(self) -> dict[str, str]:
        env = dict(os.environ)
        env.update(
            # Wine links a new prefix's Documents, Downloads and the like to this home's folders.
            HOME=str(self.root / "home"),
            XDG_CONFIG_HOME=str(self.root / "config"),
            XDG_DATA_HOME=str(self.root / "data"),
            OPENSU_SECRET_STORE="file",
        )
        if fumarole := self._fumarole():
            env.update(fumarole.environment(dict(os.environ)))
        if legendary := self._legendary():
            env.update(legendary.environment(dict(os.environ)))
        if self.sink:
            env.update(playing_to(self.sink))
        return env

    def runtime(self) -> Path:
        return Path(os.environ["XDG_RUNTIME_DIR"])

    def make(self) -> None:
        home = Path.home()
        config = Path(os.environ.get("XDG_CONFIG_HOME") or home / ".config") / "opensu"
        data = Path(os.environ.get("XDG_DATA_HOME") or home / ".local/share") / "opensu"
        if not self.added and not self.steam_apps and not self.epic_app:
            self._check_token(data / "gog-token.json")
        shutil.rmtree(self.root, ignore_errors=True)
        shutil.copytree(
            config, self.root / "config/opensu", ignore=shutil.ignore_patterns(*LEFT_OUT)
        )
        (self.root / "home").mkdir()
        copy = self.root / "data/opensu"
        # A Steam game runs in fumarole's prefix, and neither it nor an Epic game needs GOG's.
        parts = [*COPIED]
        if not self.steam_apps:
            parts += PREFIXES
        if not self.steam_apps and not self.epic_app:
            parts += GOG
        for name in parts:
            copy_tree(data / name, copy / name)
        for part in (*(data / UMU).glob("umu*[!u]"), *(data / UMU).glob("steamrt*/*")):
            if part.name != UMU_SCRATCH:
                copy_tree(part, copy / UMU / part.relative_to(data / UMU))
        for name in LINKED:
            if (data / name).exists():
                (copy / name).parent.mkdir(parents=True, exist_ok=True)
                (copy / name).symlink_to(data / name)
        self._copy_gog_games(copy)
        if self.added:
            self._add_program(copy)
        if fumarole := self._fumarole():
            fumarole.make(self.steam_apps)
        if legendary := self._legendary():
            legendary.make(self.epic_app)
        settings = self.root / "config/opensu/settings.json"
        chosen = json.loads(settings.read_text())
        chosen.setdefault("integrations", {})["lan"] = False
        settings.write_text(json.dumps(chosen))

    def prepare(self) -> None:
        if self.runner is None:
            return
        settings = self.root / "config/opensu/settings.json"
        chosen = json.loads(settings.read_text())
        chosen |= {"wineRunner": str(self.runner), "wineRunnerPins": {}}
        settings.write_text(json.dumps(chosen))

    @staticmethod
    def _check_token(token: Path) -> None:
        if not token.is_file():
            return
        left = json.loads(token.read_text()).get("expires_at", 0) - time.time()
        if left < TOKEN_SPARE_SECONDS:
            raise SystemExit(
                "the saved GOG sign-in is about to be renewed, which only the player's own openSU "
                "may do; run again after it listed the library, or with --no-gog"
            )

    @staticmethod
    def _copy_gog_games(copy: Path) -> None:
        """A game may write beside its own files, so the copy's records name copies of them."""
        records = copy / "gog-installs.json"
        if not records.is_file():
            return
        installs = json.loads(records.read_text())
        for game, install in installs.items():
            source = Path(install["path"])
            target = copy / "gog-games" / game / source.name
            copy_tree(source, target)
            install["path"] = str(target)
        records.write_text(json.dumps(installs))

    def _add_program(self, copy: Path) -> None:
        """The product's main program as an own game."""
        (copy / "gog-token.json").unlink(missing_ok=True)
        folder = Path(json.loads((copy / "gog-installs.json").read_text())[self.added]["path"])
        info = json.loads((folder / f"goggame-{self.added}.info").read_text(encoding="utf-8-sig"))
        task = next(task for task in info["playTasks"] if task.get("isPrimary"))
        program = folder / task["path"].replace("\\", "/")
        kind, own = ADDED.split(":")
        game = {"id": own, "title": info["name"], "file": str(program), "origin": "file"}
        game["workingDirectory"] = str(program.parent)
        (copy / "own-games.json").write_text(json.dumps({"next": int(own) + 1, "games": [game]}))
        copy_tree(copy / "wine-prefix", copy / "wine-prefixes" / f"{kind}-{own}")
