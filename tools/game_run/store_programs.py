"""Stand-ins for the store programs openSU runs, put first on a run's PATH: they start the
player's own and hold back what would reach the player's accounts."""

import json
import shutil
from pathlib import Path

# What a launch passes the game about its player.
NOBODY = {"account_id": "0" * 32, "displayName": "Player"}


def stand_in_fumarole(folder: Path, program: Path | None) -> None:
    """fumarole (`program`, else the one on PATH), which uploads nothing to Steam Cloud."""
    found = program or shutil.which("fumarole")
    if found is None:
        return
    _write(
        folder / "fumarole",
        'if [ "$1" = launch ]; then\n'
        '    app=$2\n    shift 2\n    set -- launch "$app" --no-cloud-upload "$@"\n'
        f'fi\nexec "{Path(found).resolve()}" "$@"\n',
    )


def stand_in_legendary(folder: Path, config: Path) -> None:
    """legendary, offline and without the player's Epic sign-in, which only their own may renew;
    `config` is its folder as the run sees it."""
    found = shutil.which("legendary")
    if found is None or not (config / "installed.json").is_file():
        return
    installed = json.loads((config / "installed.json").read_text())
    metadata = [config / "metadata" / f"{app}.json" for app in installed]
    listed = folder / "legendary.json"
    listed.write_text(json.dumps([json.loads(path.read_text()) for path in metadata]))
    (config / "user.json").write_text(json.dumps(NOBODY))
    program = Path(found).resolve()
    _write(
        folder / "legendary",
        "case $1 in\n"
        f'list) exec cat "{listed}" ;;\n'
        f'launch) app=$2; shift 2; exec "{program}" launch "$app" --offline "$@" ;;\n'
        f'list-installed) exec "{program}" "$@" ;;\n'
        "esac\n"
        'echo "$1 needs the sign-in, which a hidden run has not" >&2\nexit 1\n',
    )


def _write(path: Path, script: str) -> None:
    path.write_text(f"#!/bin/sh\n{script}")
    path.chmod(0o755)
