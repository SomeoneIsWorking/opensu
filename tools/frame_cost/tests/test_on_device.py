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
