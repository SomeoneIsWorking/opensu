"""The checker finds each fault in a plugin that has only that one."""

import sys
from pathlib import Path

import pytest

from tools.plugin_check.cli import main

PLUGIN = Path(__file__).with_name("faulty_plugin.py")


def run(fault: str) -> int:
    return main(
        ["--timeout", "3", "--install", "a", "--file", str(PLUGIN), "--"]
        + [sys.executable, str(PLUGIN), fault]
    )


def test_a_sound_plugin_passes() -> None:
    assert run("none") == 0


@pytest.mark.parametrize(
    ("fault", "told"),
    [
        ("chatter", "not JSON"),
        ("wrong-contract", "contract"),
        ("silent", "not answered"),
        ("ends", "it ended while"),
        ("knows-everything", "unknown_request"),
        ("same-ids", "same id"),
        ("no-title", "title"),
        ("ignores-cancel", "cancelled"),
        ("installs-nothing", "does not show the installed game"),
        ("relative-program", "full path"),
        ("lingers", "did not end"),
    ],
)
def test_a_fault_is_found(fault: str, told: str, capsys: pytest.CaptureFixture[str]) -> None:
    assert run(fault) == 1
    assert told in capsys.readouterr().out
