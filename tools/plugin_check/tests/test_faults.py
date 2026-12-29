"""The checker finds each fault in a plugin that has only that one."""

import sys
from pathlib import Path

import pytest

from tools.plugin_check.cli import main

PLUGIN = Path(__file__).with_name("faulty_plugin.py")


def run(fault: str, folder: Path) -> int:
    return main(
        ["--timeout", "3", "--install", "a", "--file", str(PLUGIN), "--"]
        + [sys.executable, str(PLUGIN), fault, str(folder)]
    )


def test_a_sound_plugin_passes(tmp_path: Path) -> None:
    assert run("none", tmp_path) == 0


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
        ("path-id", "../a"),
        ("ignores-cancel", "cancelled"),
        ("installs-nothing", "does not show the installed game"),
        ("relative-program", "full path"),
        ("lingers", "did not end"),
        ("one-at-a-time", "second run"),
        ("forgets", "a new run"),
    ],
)
def test_a_fault_is_found(
    fault: str, told: str, tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    assert run(fault, tmp_path) == 1
    assert told in capsys.readouterr().out


@pytest.mark.parametrize(("fault", "code"), [("signed-out", 0), ("signed-out-of-nothing", 1)])
def test_only_a_plugin_with_accounts_may_ask_for_a_sign_in(
    fault: str, code: int, tmp_path: Path
) -> None:
    assert main(["--timeout", "3", "--", sys.executable, str(PLUGIN), fault, str(tmp_path)]) == code
