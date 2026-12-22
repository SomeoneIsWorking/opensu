"""The update moves a checkout to main and builds with the machine's own options."""

import subprocess
from pathlib import Path

import pytest

from tools.deploy import update


def git(repo: Path, *words: str) -> str:
    identity = ["-c", "user.name=t", "-c", "user.email=t@example.invalid"]
    return subprocess.run(
        ["git", "-C", str(repo), *identity, *words], check=True, capture_output=True, text=True
    ).stdout.strip()


def commit(repo: Path, text: str) -> str:
    (repo / "file").write_text(text)
    git(repo, "add", "file")
    git(repo, "commit", "-m", text)
    return git(repo, "rev-parse", "--short", "HEAD")


@pytest.fixture
def clone(tmp_path: Path) -> tuple[Path, Path]:
    origin = tmp_path / "origin"
    origin.mkdir()
    git(origin, "init", "-b", "main")
    commit(origin, "one")
    git(tmp_path, "clone", str(origin), "copy")
    return origin, tmp_path / "copy"


@pytest.mark.parametrize("detached", [False, True])
def test_a_checkout_moves_to_main(clone: tuple[Path, Path], detached: bool) -> None:
    origin, copy = clone
    if detached:
        git(copy, "checkout", "--detach")
    latest = commit(origin, "two")
    assert update.move_to_main(copy) == latest
    assert (copy / "file").read_text() == "two"


def test_uncommitted_changes_are_refused(clone: tuple[Path, Path]) -> None:
    origin, copy = clone
    commit(origin, "two")
    (copy / "file").write_text("mine")
    with pytest.raises(SystemExit, match="uncommitted"):
        update.move_to_main(copy)
    assert (copy / "file").read_text() == "mine"


def test_the_machine_file_shapes_the_build(tmp_path: Path) -> None:
    path = tmp_path / "opensu-build.toml"
    assert update.read_machine(path) == update.Machine()
    path.write_text('options = ["--pyrowave", "off"]\nthrough = ["queue", "opensu"]\n')
    command = update.install_command(update.read_machine(path))
    assert command[:3] == ["queue", "opensu", "uv"]
    assert command[-2:] == ["--pyrowave", "off"]
    path.write_text('option = ["--pyrowave"]\n')
    with pytest.raises(SystemExit, match="unknown option"):
        update.read_machine(path)
