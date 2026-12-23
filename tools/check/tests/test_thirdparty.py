"""The third-party root forgets superseded prefixes and the sources only they came from."""

import os
import time
from pathlib import Path

from tools.check import thirdparty


def _idle(path: Path) -> None:
    long_ago = time.time() - 5 * 86400
    os.utime(path, (long_ago, long_ago))


def _prefix(root: Path, name: str, commit: str) -> Path:
    path = root / name
    path.mkdir()
    (path / thirdparty.COMPLETE).write_text(f"pin set(OPENSU_SDL_COMMIT {commit})\n")
    return path


def test_only_what_nothing_uses_goes(tmp_path: Path) -> None:
    current = _prefix(tmp_path, "linux-x86_64-sdl-aa", "c1")
    superseded = _prefix(tmp_path, "linux-x86_64-sdl-bb", "c2")
    _prefix(tmp_path, "linux-x86_64-sdl-cc", "c3")
    other_platform = _prefix(tmp_path, "android-x86_64-sdl-dd", "c4")
    for prefix in (current, superseded, other_platform):
        _idle(prefix / thirdparty.COMPLETE)
    broken_off = tmp_path / "linux-x86_64-sdl-ee.12"
    broken_off.mkdir()
    _idle(broken_off)
    (tmp_path / "linux-x86_64-sdl-ff.13").mkdir()
    for commit in ("c1", "c2", "c3", "c4", "c5"):
        source = tmp_path / thirdparty.SOURCES / f"SDL-{commit}"
        source.mkdir(parents=True)
        if commit != "c5":
            _idle(source)

    dropped = thirdparty.drop_unused(tmp_path, [current])

    assert [path.name for path in dropped] == [superseded.name, broken_off.name, "SDL-c2"]
    assert not any(path.exists() for path in dropped)


def test_what_another_build_took_is_left_to_it(tmp_path: Path) -> None:
    gone = tmp_path / "linux-x86_64-sdl-bb"

    assert not thirdparty._drop(tmp_path, gone)
    assert list(tmp_path.iterdir()) == []
