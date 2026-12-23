"""A Linux install as one folder per version, the layout openSU updates itself in
(src/update/versioned_install.hpp): the tree goes to <prefix>/lib/opensu/<version>; the first
install points <prefix>/lib/opensu/current at it, a later one points `next` at it, and openSU moves
`current` there at its next start, keeping the previous version. Reinstalling the version current
installs over it. The commands in <prefix>/bin link through `current`, and the menu entry, the file
manager's Add to openSU and the icons are placed in <prefix>/share, both entries starting
<prefix>/bin/opensu. The copies of the shipped assets an install of the old unversioned layout left
in <prefix>/share/opensu, which is also openSU's data folder, are removed, so the player's folders
hold only the player's own."""

import os
import re
import shutil
from pathlib import Path

ROOT = Path("lib") / "opensu"
CURRENT = "current"
NEXT = "next"
ENTRY = Path("share") / "applications" / "opensu.desktop"
SERVICE_MENU = Path("share") / "kio" / "servicemenus" / "opensu-add.desktop"
ICONS = Path("share") / "icons" / "hicolor" / "scalable" / "apps"
ASSETS = Path("share") / "opensu"
VERSION_HEADER = Path("src") / "app" / "generated" / "build_version.hpp"


def build_version(cmake_dir: Path) -> str:
    """The version the build in `cmake_dir` names itself (build_version.hpp)."""
    header = cmake_dir / VERSION_HEADER
    found = re.search(r'buildVersion = "([^"]*)"', header.read_text(encoding="utf-8"))
    if found is None or not found.group(1) or found.group(1).startswith("."):
        raise RuntimeError(f"{header} names no version; build first")
    return found.group(1)


def version_dir(prefix: Path, version: str) -> Path:
    return prefix / ROOT / version


def relink(link: Path, target: str) -> None:
    """Points `link` at `target` in one step, through a link beside it renamed over it."""
    fresh = link.with_name(f".{link.name}.new")
    fresh.unlink(missing_ok=True)
    fresh.symlink_to(target)
    os.replace(fresh, link)


def remove_old_assets(prefix: Path, tree: Path) -> list[Path]:
    """Removes each file of <prefix>/share/opensu that `tree` ships at the same place, and the
    folders that leaves empty; a file the tree does not ship is kept. Returns what went."""
    shipped = tree / ASSETS
    data = prefix / ASSETS
    removed: list[Path] = []
    if not shipped.is_dir() or not data.is_dir() or data.resolve() == shipped.resolve():
        return removed
    for asset in sorted(shipped.rglob("*")):
        copy = data / asset.relative_to(shipped)
        if asset.is_file() and copy.is_file() and not copy.is_symlink():
            copy.unlink()
            removed.append(copy)
    for folder in sorted((p for p in shipped.rglob("*") if p.is_dir()), reverse=True):
        copy = data / folder.relative_to(shipped)
        if copy.is_dir() and not copy.is_symlink() and not any(copy.iterdir()):
            copy.rmdir()
            removed.append(copy)
    return removed


def place(prefix: Path, version: str) -> None:
    """Points `current` or `next` at the installed `version` and links the commands, menu entry
    and icon into `prefix`."""
    root = prefix / ROOT
    tree = root / version
    current = root / CURRENT
    if not current.is_symlink():
        relink(current, version)
        print(f"+ {current} -> {version}", flush=True)
    elif os.readlink(current) != version:
        relink(root / NEXT, version)
        print(f"+ {root / NEXT} -> {version}, current at openSU's next start", flush=True)
    bin_dir = prefix / "bin"
    bin_dir.mkdir(parents=True, exist_ok=True)
    for command in sorted((tree / "bin").iterdir()):
        link = bin_dir / command.name
        relink(link, os.path.relpath(current / "bin" / command.name, bin_dir))
    for name in (ENTRY, SERVICE_MENU):
        entry = prefix / name
        entry.parent.mkdir(parents=True, exist_ok=True)
        text = (tree / name).read_text(encoding="utf-8")
        entry.write_text(
            re.sub(r"^Exec=.*?( --add %f)?$", rf"Exec={bin_dir / 'opensu'}\1", text, flags=re.M),
            encoding="utf-8",
        )
        entry.chmod((tree / name).stat().st_mode & 0o777)
    icons = prefix / ICONS
    icons.mkdir(parents=True, exist_ok=True)
    for icon in sorted((tree / ICONS).iterdir()):
        shutil.copyfile(icon, icons / icon.name)
    if removed := remove_old_assets(prefix, tree):
        print(
            f"- {len(removed)} shipped copies the old layout left in {prefix / ASSETS}",
            flush=True,
        )
