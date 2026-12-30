"""Whether the file a game describes its mods in holds, and what lies where it says."""

import json
import os
import sys
from collections.abc import Callable
from pathlib import Path

from jsonschema import Draft202012Validator

from tools.port_check.started_port import BrokenPort

SCHEMA = Path(__file__).resolve().parents[2] / "sdk" / "port" / "mods.schema.json"


def _read(file: Path) -> dict:
    try:
        return json.loads(file.read_text(encoding="utf-8"))
    except OSError as error:
        raise BrokenPort(f"{file} cannot be read: {error.strerror}") from error
    except ValueError as error:
        raise BrokenPort(f"{file} is not JSON: {error}") from error


def _folder(rules: dict, program: Path) -> Path:
    home = Path.home()
    support = home / "Library" / "Application Support"
    mac = sys.platform == "darwin"
    roots = {
        "data": Path(os.environ.get("XDG_DATA_HOME") or home / ".local" / "share"),
        "config": Path(os.environ.get("XDG_CONFIG_HOME") or home / ".config"),
        "program": program,
    }
    if mac:
        roots |= {"data": support, "config": support}
    return roots[rules["folder"]["in"]] / rules["folder"]["path"]


def _field(about: dict, key: str) -> object:
    value: object = about
    for step in key.split("/"):
        value = value.get(step) if isinstance(value, dict) else None
    return value


def _mod(rules: dict, entry: Path) -> str | None:
    """What a mod says it is called; nothing for what is no mod."""
    folders = rules.get("folders")
    if entry.is_dir() and folders and (entry / folders["about"]).is_file():
        about = _read(entry / folders["about"])
        name = _field(about, folders["name"]) if "name" in folders else entry.name
        if not isinstance(name, str) or not name:
            raise BrokenPort(f"the mod {entry.name} has no name under {folders['name']!r}")
        return name
    if entry.is_file() and entry.name.lower().endswith(tuple(rules.get("files", ()))):
        return entry.name
    return None


def check_mods(file: Path, program: Path, report: Callable[[str], None]) -> None:
    """`program` is the folder the game's program is in."""
    rules = _read(file)
    faults = list(Draft202012Validator(_read(SCHEMA)).iter_errors(rules))
    if faults:
        where = "/".join(str(part) for part in faults[0].absolute_path) or "the file"
        raise BrokenPort(f"how it takes mods: {where}: {faults[0].message[:300]}")
    folder = _folder(rules, program)
    lying = sorted(folder.iterdir()) if folder.is_dir() else []
    mods = [name for entry in lying if (name := _mod(rules, entry))]
    report(f"mods go to {folder}: {', '.join(mods) or 'none there now'}")
