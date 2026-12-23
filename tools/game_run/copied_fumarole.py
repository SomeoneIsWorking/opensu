"""A copy of the player's fumarole for one run: its prefix and some games, with their sign-in only
read and nothing uploaded to Steam Cloud."""

import os
import re
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path

COPIED = ("prefix", "manifests", "userdata")
# What fumarole itself installs beside a game: Steam's redistributables and its signed client.
SHARED_APPS = ("228980", "1007")
INSTALL_PATH = re.compile(r'("path"\s+")([^"]+)(")')


def copy_tree(source: Path, target: Path) -> None:
    """Copies `source`, if there is one, sharing its blocks where the disk can."""
    if source.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["cp", "-a", "--reflink=auto", str(source), str(target)], check=True)


def cut_links_out(prefix: Path) -> None:
    """Gives the copied prefix's users folders of their own where a link led to the player's."""
    for link in [path for path in (prefix / "drive_c/users").rglob("*") if path.is_symlink()]:
        if not link.resolve().is_relative_to(prefix.resolve()):
            link.unlink()
            link.mkdir()


@dataclass(frozen=True)
class CopiedFumarole:
    """The copy at `root`, of the player's data directory `data`, run by `program`."""

    root: Path
    data: Path
    program: Path

    @property
    def _bin(self) -> Path:
        return self.root / "bin"

    def environment(self, base: dict[str, str]) -> dict[str, str]:
        config = Path(base.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "fumarole"
        return {
            "PATH": f"{self._bin}{os.pathsep}{base['PATH']}",
            "FUMAROLE_CONFIG_DIR": str(config),
            "FUMAROLE_DATA_DIR": str(self.root),
        }

    def make(self, apps: tuple[str, ...]) -> None:
        for name in COPIED:
            copy_tree(self.data / name, self.root / name)
        cut_links_out(self.root / "prefix")
        for app in (*apps, *SHARED_APPS):
            self._copy_app(app)
        self._bin.mkdir()
        starter = self._bin / "fumarole"
        starter.write_text(
            "#!/bin/sh\n"
            'if [ "$1" = launch ]; then\n'
            '    app=$2\n    shift 2\n    set -- launch "$app" --no-cloud-upload "$@"\n'
            f'fi\nexec "{self.program}" "$@"\n'
        )
        starter.chmod(0o755)

    def _copy_app(self, app: str) -> None:
        records = self.data / "installed" / app
        copy_tree(records, self.root / "installed" / app)
        for record in (self.root / "installed" / app).glob("*.vdf"):
            text = record.read_text()
            found = INSTALL_PATH.search(text)
            if found is None:
                raise SystemExit(f"{records / record.name} names no folder")
            source = Path(found[2])
            target = self.root / "apps" / record.stem / source.name
            copy_tree(source, target)
            record.write_text(text[: found.start(2)] + str(target) + text[found.end(2) :])


def installed_program() -> Path:
    """The fumarole openSU would run."""
    found = shutil.which("fumarole")
    if found is None:
        raise SystemExit("no fumarole on PATH; pass --fumarole")
    return Path(found).resolve()
