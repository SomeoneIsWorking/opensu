"""Puts packed plugins in a checkout of the plugins' repository, and writes and signs its index.

    uv run --frozen python -m tools.plugin_index add ../opensu-plugins ZIP ...
    uv run --frozen python -m tools.plugin_index sign ../opensu-plugins

add   unpacks each opensu-plugin-<id>-<version>-<system>.zip (tools/package/plugins.py) into
      plugins/<id>/<system>/, in place of what is there. Commit the folder next.
sign  writes index.json, which openSU reads (src/plugin/plugin_catalogue.hpp), with its revision
      raised: each plugin at the commit that last changed it, its files by system with their size
      and SHA-256, and what plugins/<id>/about.json says for the player (author, licence, note).
      Signs it (tools/signed_feed.py) into index.json.sig. Commit both files together.

openSU gets the plugins from the `main` branch on GitHub, so nothing is offered before the push.
"""

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import zipfile
from pathlib import Path

from tools import signed_feed

INDEX = "index.json"
ABOUT = "about.json"
ZIP_NAME = re.compile(
    r"opensu-plugin-(?P<id>[a-z0-9-]+?)-(?P<version>\d[\d.]*)-(?P<system>\w+-\w+)\.zip"
)


def add(repository: Path, archive: Path) -> Path:
    """The plugin's folder for the archive's system, with the archive's files alone."""
    named = ZIP_NAME.fullmatch(archive.name)
    if named is None:
        raise SystemExit(f"{archive.name} is not named as a packed plugin")
    folder = repository / "plugins" / named["id"] / named["system"]
    with zipfile.ZipFile(archive) as packed:
        if any("/" in name or name.startswith(".") for name in packed.namelist()):
            raise SystemExit(f"{archive.name} has folders or hidden files")
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        packed.extractall(folder)
    return folder


def _git(repository: Path, *arguments: str) -> str:
    return subprocess.run(
        ["git", "-C", str(repository), *arguments], check=True, capture_output=True, text=True
    ).stdout.strip()


def _commit_of(repository: Path, folder: Path) -> str:
    """The last commit that changed `folder`; refused while it has changes no commit holds."""
    inside = folder.relative_to(repository).as_posix()
    if _git(repository, "status", "--porcelain", "--ignored", "--", inside):
        raise SystemExit(f"{inside} has changes that are not committed: commit it first")
    return _git(repository, "log", "-1", "--format=%H", "--", inside)


def _files_of(folder: Path) -> list[dict[str, object]]:
    return [
        {
            "path": file.name,
            "size": file.stat().st_size,
            "sha256": hashlib.sha256(file.read_bytes()).hexdigest(),
        }
        for file in sorted(folder.iterdir())
    ]


def _entry_of(repository: Path, folder: Path) -> dict[str, object]:
    about = json.loads((folder / ABOUT).read_text(encoding="utf-8"))
    systems = sorted(path for path in folder.iterdir() if path.is_dir())
    manifests = [json.loads((system / "plugin.json").read_text()) for system in systems]
    versions = {manifest["version"] for manifest in manifests}
    if len(versions) != 1:
        raise SystemExit(f"{folder.name} is of versions {', '.join(sorted(versions))}")
    return {
        "id": folder.name,
        "name": manifests[0]["name"],
        **{key: about[key] for key in ("author", "licence", "note")},
        "version": versions.pop(),
        "commit": _commit_of(repository, folder),
        "builds": {system.name: _files_of(system) for system in systems},
    }


def write(repository: Path) -> bool:
    """Writes the index with its revision raised; false when nothing in it changed."""
    file = repository / INDEX
    before = json.loads(file.read_text()) if file.is_file() else {}
    folders = sorted(path for path in (repository / "plugins").iterdir() if path.is_dir())
    entries = [_entry_of(repository, folder) for folder in folders]
    if entries == before.get("plugins"):
        return False
    index = {"revision": before.get("revision", 0) + 1, "plugins": entries}
    file.write_text(json.dumps(index, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(
        prog="tools.plugin_index",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    commands = parser.add_subparsers(dest="command", required=True)
    adds = commands.add_parser("add", help="put packed plugins in the repository")
    signs = commands.add_parser("sign", help="write and sign the index")
    for command in (adds, signs):
        command.add_argument("repository", type=Path, help="the plugins' repository")
    adds.add_argument("archives", type=Path, nargs="+", metavar="ZIP")
    signs.add_argument(
        "--key", type=Path, default=signed_feed.DEFAULT_KEY, help="the private key (PEM)"
    )
    args = parser.parse_args()
    repository = args.repository.resolve()
    if args.command == "add":
        for archive in args.archives:
            print(add(repository, archive))
    elif write(repository):
        signed_feed.sign(repository / INDEX, args.key)
    else:
        print(f"{INDEX} is up to date")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
