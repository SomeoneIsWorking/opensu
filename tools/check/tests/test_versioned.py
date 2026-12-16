"""The versioned install removes the shipped copies the old layout left in the data folder."""

from pathlib import Path

from tools.check import versioned


def write(path: Path, text: str = "x") -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def test_old_shipped_copies_go_and_the_players_files_stay(tmp_path: Path) -> None:
    tree = tmp_path / "lib" / "opensu" / "1.0"
    write(tree / "share" / "opensu" / "interface-themes" / "glass" / "theme.json")
    write(tree / "share" / "opensu" / "emulators.json")
    data = tmp_path / "share" / "opensu"
    write(data / "interface-themes" / "glass" / "theme.json", "older")
    write(data / "interface-themes" / "mine" / "theme.json")
    write(data / "emulators.json")
    write(data / "gog-token.json")

    removed = versioned.remove_old_assets(tmp_path, tree)

    assert not (data / "interface-themes" / "glass").exists()
    assert not (data / "emulators.json").exists()
    assert (data / "interface-themes" / "mine" / "theme.json").is_file()
    assert (data / "gog-token.json").is_file()
    assert data / "emulators.json" in removed
    assert versioned.remove_old_assets(tmp_path, tree) == []
