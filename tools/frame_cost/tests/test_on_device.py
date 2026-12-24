"""The part of a device run that reads what the game is still writing."""

import pytest

from tools.frame_cost import on_device


@pytest.mark.parametrize(
    ("text", "whole"),
    [("", 0), ('{"a": 1', 0), ('{"a": 1}\n{"b"', 1), ('{"a": 1}\n{"b": 2}\n', 2)],
)
def test_a_line_half_written_is_left(tmp_path, monkeypatch, text, whole):
    monkeypatch.setattr(on_device, "WORK", tmp_path)
    (tmp_path / "batches.jsonl").write_text(text)
    assert len(object.__new__(on_device.Run).batches()) == whole


def test_a_draw_over_the_lasting_limit_is_a_boost(tmp_path, monkeypatch):
    limit = tmp_path / "current_value"
    limit.write_text("15\n")
    monkeypatch.setattr(on_device, "LASTING", str(limit))
    assert on_device.Run.boosts(19.0) and not on_device.Run.boosts(15.4)
    monkeypatch.setattr(on_device, "LASTING", str(tmp_path / "none"))
    assert not on_device.Run.boosts(19.0)


def test_placed_files_replace_and_add_and_leave_nothing(tmp_path, monkeypatch):
    monkeypatch.setattr(on_device, "WORK", tmp_path / "work")
    data = tmp_path / "game"
    given = tmp_path / "work/placed"
    (data / "Managed").mkdir(parents=True)
    (given / "Managed").mkdir(parents=True)
    (data / "list.json").write_text("own")
    (given / "list.json").write_text("changed")
    (given / "Managed/new.dll").write_text("added")

    placed = on_device.Placed()
    placed.put({f"{data}/{name}": f"placed/{name}" for name in ("list.json", "Managed/new.dll")})
    assert (data / "list.json").read_text() == "changed"
    assert (data / "Managed/new.dll").read_text() == "added"

    placed.end()
    assert (data / "list.json").read_text() == "own"
    assert [str(f.relative_to(data)) for f in data.rglob("*") if f.is_file()] == ["list.json"]


def test_a_file_for_a_folder_the_game_lacks_is_refused(tmp_path, monkeypatch):
    monkeypatch.setattr(on_device, "WORK", tmp_path)
    with pytest.raises(on_device.Stopped, match="no folder"):
        on_device.Placed().put({f"{tmp_path}/none/file": "file"})
