"""The stand-in for fumarole, put first on a run's PATH: it starts the player's own and holds back
what would reach the player's account."""

import shutil
from pathlib import Path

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


def _write(path: Path, script: str) -> None:
    path.write_text(f"#!/bin/sh\n{script}")
    path.chmod(0o755)
