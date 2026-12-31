"""The checker finds each fault in a port that has only that one."""

import sys
from pathlib import Path

import pytest

from tools.port_check.cli import main

PORT = Path(__file__).with_name("faulty_port.py")


def run(fault: str, folder: Path) -> int:
    return main(
        ["--timeout", "2", "--set", "--saves", "--suspend", "--online", "--"]
        + [sys.executable, str(PORT), fault, str(folder / "options.json")]
    )


def test_a_sound_port_passes(tmp_path: Path) -> None:
    assert run("none", tmp_path) == 0


def test_a_port_that_can_suspend_only_once_started_passes(tmp_path: Path) -> None:
    assert (
        main(
            ["--timeout", "2", "--suspend", "--", sys.executable, str(PORT), "still-starting"]
            + [str(tmp_path / "options.json")]
        )
        == 0
    )


@pytest.mark.parametrize(
    ("fault", "told"),
    [
        ("ends", "ended with status 3"),
        ("stays-away", "did not connect"),
        ("chatter", "not JSON"),
        ("wrong-contract", "contract"),
        ("silent", "not answered"),
        ("knows-everything", "unknown_request"),
        ("same-ids", "same id"),
        ("out-of-range", "outside its range"),
        ("split-section", "follow each other"),
        ("no-name", "options"),
        ("takes-anything", "does not allow"),
        ("sets-nothing", "shows another value"),
        ("cannot-load", "cannot load"),
        ("leaves", "when openSU closed the socket"),
        ("forgets", "with hello"),
        ("no-code", "The network is down."),
        ("shares-nothing", "no file"),
        ("shares-outside", "outside its folder"),
        ("never-leaves", "it was left and is waiting"),
        ("no-reason", "without a reason"),
        ("stays-open", "after it suspended"),
        ("starts-over", "does not go on"),
        ("never-tells", "the end of resume"),
        ("disk-full", "The disk is full."),
        ("never-ready", "The game is still starting."),
    ],
)
def test_a_fault_is_found(
    fault: str, told: str, tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    assert run(fault, tmp_path) == 1
    assert told in capsys.readouterr().out
