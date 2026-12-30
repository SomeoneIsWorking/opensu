"""A description of mods that would mislead openSU is refused, and the mods it finds are named."""

import json
from pathlib import Path

import pytest

from tools.port_check.mods import check_mods
from tools.port_check.started_port import BrokenPort

EXAMPLE = Path(__file__).resolve().parents[3] / "sdk" / "port" / "example" / "mods.json"


def test_the_mods_that_lie_there_are_named(tmp_path: Path) -> None:
    mods = tmp_path / "crossing" / "mods"
    (mods / "big").mkdir(parents=True)
    (mods / "big" / "mod.json").write_text('{"name": "Big square"}')
    (mods / "left-over").mkdir()
    told: list[str] = []
    check_mods(EXAMPLE, tmp_path, told.append)
    assert told == [f"mods go to {mods}: Big square"]


def test_a_mod_without_the_name_it_should_have_is_a_fault(tmp_path: Path) -> None:
    mod = tmp_path / "crossing" / "mods" / "big"
    mod.mkdir(parents=True)
    (mod / "mod.json").write_text('{"title": "Big square"}')
    with pytest.raises(BrokenPort, match="no name"):
        check_mods(EXAMPLE, tmp_path, print)


@pytest.mark.parametrize("path", ["", "/etc", "../mods", "mods/../..", "a//b", "mods/"])
def test_a_folder_that_is_not_the_games_own_is_refused(path: str, tmp_path: Path) -> None:
    rules = json.loads(EXAMPLE.read_text())
    rules["folder"]["path"] = path
    file = tmp_path / "mods.json"
    file.write_text(json.dumps(rules))
    with pytest.raises(BrokenPort, match="folder/path"):
        check_mods(file, tmp_path, print)
