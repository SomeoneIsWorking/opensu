"""A build configures its tree when the plan's command changed, and only then."""

from collections.abc import Mapping
from pathlib import Path

import pytest

from tools.check import cmake, deps


def test_a_current_tree_is_not_configured_again(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    ran = []
    command = ["cmake", "-DA=1"]

    def configure_tree(words: list[str], env: Mapping[str, str]) -> None:
        ran.append(list(words))
        (tmp_path / "cmake").mkdir(exist_ok=True)

    monkeypatch.setattr(cmake, "prepare", lambda plan, env: None)
    monkeypatch.setattr(cmake.Plan, "configure_args", lambda self, env: list(command))
    monkeypatch.setattr(cmake.process, "run", configure_tree)
    monkeypatch.setattr(cmake, "compiler_id", lambda tree, language: "Clang")
    plan = cmake.Plan(build_dir=tmp_path, deps=deps.Deps(tmp_path / "deps"))

    cmake.ensure_configured(plan, {})
    cmake.ensure_configured(plan, {})
    assert ran == [["cmake", "-DA=1"]]

    command[1] = "-DA=2"
    cmake.ensure_configured(plan, {})
    assert ran[1:] == [["cmake", "-DA=2"]]
