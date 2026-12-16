"""A Linux install as one folder per version, the layout openSU updates itself in
(src/update/versioned_install.hpp): the tree goes to <prefix>/lib/opensu/<version>; the first
install points <prefix>/lib/opensu/current at it, a later one points `next` at it, and openSU moves
`current` there at its next start, keeping the previous version. Reinstalling the version current
installs over it. The commands in <prefix>/bin link through `current`, and the menu entry and the
icons are placed in <prefix>/share, the entry starting <prefix>/bin/opensu."""

import os
import re
import shutil
from pathlib import Path

ROOT = Path("lib") / "opensu"
CURRENT = "current"
NEXT = "next"
ENTRY = Path("share") / "applications" / "opensu.desktop"
ICONS = Path("share") / "icons" / "hicolor" / "scalable" / "apps"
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
    entry = prefix / ENTRY
    entry.parent.mkdir(parents=True, exist_ok=True)
    text = (tree / ENTRY).read_text(encoding="utf-8")
    entry.write_text(
        re.sub(r"^Exec=.*$", f"Exec={bin_dir / 'opensu'}", text, flags=re.MULTILINE),
        encoding="utf-8",
    )
    icons = prefix / ICONS
    icons.mkdir(parents=True, exist_ok=True)
    for icon in sorted((tree / ICONS).iterdir()):
        shutil.copyfile(icon, icons / icon.name)
