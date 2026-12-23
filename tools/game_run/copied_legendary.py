"""A copy of one of legendary's installed games for one run: started offline, without the player's
Epic sign-in, which only their own legendary may renew."""

import json
import os
import shutil
from dataclasses import dataclass
from pathlib import Path

from tools.game_run.copied_tree import copy_tree

# What a launch passes the game about its player.
NOBODY = {"account_id": "0" * 32, "displayName": "Player"}


@dataclass(frozen=True)
class CopiedLegendary:
    """The copy under `root`, whose `config` is its legendary's, of the player's `source`."""

    root: Path
    config: Path
    source: Path
    program: Path

    @property
    def _bin(self) -> Path:
        return self.root / "bin"

    def environment(self, base: dict[str, str]) -> dict[str, str]:
        return {
            "PATH": f"{self._bin}{os.pathsep}{base['PATH']}",
            "LEGENDARY_CONFIG_PATH": str(self.config),
        }

    def make(self, app: str) -> None:
        installed = json.loads((self.source / "installed.json").read_text())
        if app not in installed:
            raise SystemExit(f"legendary has no {app} installed")
        install = installed[app]
        folder = Path(install["install_path"])
        copy_tree(folder, self.root / "games" / folder.name)
        install["install_path"] = str(self.root / "games" / folder.name)
        metadata = self.source / "metadata" / f"{app}.json"
        (self.config / "metadata").mkdir(parents=True)
        shutil.copy2(metadata, self.config / "metadata")
        shutil.copy2(self.source / "assets.json", self.config)
        (self.config / "installed.json").write_text(json.dumps({app: install}))
        (self.config / "user.json").write_text(json.dumps(NOBODY))
        self._bin.mkdir(parents=True)
        listed = self._bin / "list.json"
        listed.write_text(json.dumps([json.loads(metadata.read_text())]))
        starter = self._bin / "legendary"
        starter.write_text(
            "#!/bin/sh\n"
            "case $1 in\n"
            f'list) exec cat "{listed}" ;;\n'
            f'launch) app=$2; shift 2; exec "{self.program}" launch "$app" --offline "$@" ;;\n'
            f'list-installed) exec "{self.program}" "$@" ;;\n'
            "esac\n"
            'echo "$1 needs the sign-in, which a copy has not" >&2\nexit 1\n'
        )
        starter.chmod(0o755)


def installed_program() -> Path:
    """The legendary openSU would run."""
    found = shutil.which("legendary")
    if found is None:
        raise SystemExit("no legendary on PATH")
    return Path(found).resolve()
