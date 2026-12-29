"""`run_apart` on a made-up home: read in place, written apart, nothing left."""

import os
import signal
import subprocess
import sys
import time
from pathlib import Path

import pytest

from tools.game_run.apart import X_SOCKETS, run_apart

GAME = b"level " * 1000

pytestmark = pytest.mark.skipif(sys.platform != "linux", reason="namespaces are Linux's")


@pytest.fixture
def home(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    home = tmp_path / "home"
    (home / "Games/A, B: C").mkdir(parents=True)
    (home / "Games/A, B: C/data.pak").write_bytes(GAME)
    (home / ".local/share/prefix").mkdir(parents=True)
    (home / ".local/share/prefix/save").write_text("the player's")
    (home / ".profile").write_text("theirs")
    (home / "repo").mkdir()
    monkeypatch.setenv("HOME", str(home))
    return home


def _seen(home: Path) -> dict[str, bytes]:
    return {
        str(path.relative_to(home)): path.read_bytes()
        for path in home.rglob("*")
        if path.is_file() and "repo" not in path.parts
    }


def _play(home: Path) -> int:
    game, save = home / "Games/A, B: C", home / ".local/share/prefix/save"
    assert (game / "data.pak").read_bytes() == GAME
    with (game / "data.pak").open("r+b") as pak:
        pak.write(b"PATCH")
    (game / "crash.log").write_text("new")
    save.write_text("the run's")
    save.with_name("other").mkdir()
    (home / ".local/share/prefix/save").rename(save.with_name("moved"))
    with pytest.raises(OSError, match="Read-only"):
        (home / ".profile").write_text("run")
    (home / "repo/work/shot.png").write_text("kept")
    if X_SOCKETS.is_dir():
        assert X_SOCKETS.stat().st_uid == os.getuid()
    return 7


def test_a_run_reads_in_place_and_writes_apart(home: Path) -> None:
    before = _seen(home)
    assert run_apart(home / "repo/work", [], lambda _: _play(home)) == 7
    assert _seen(home) == before
    assert os.listdir(home / "repo/work") == ["shot.png"]


def _start(home: Path, act: str, within: tuple[str, ...] = ()) -> subprocess.Popen[str]:
    code = (
        "import subprocess, time, pathlib\n"
        "from tools.game_run.apart import run_apart\n"
        f"home = pathlib.Path({str(home)!r})\n"
        "def act(_folder):\n"
        "    (home / '.local/share/prefix/save').write_text('the run')\n"
        "    subprocess.Popen(['sleep', '321'], start_new_session=True)\n"
        f"    {act}\n"
        "raise SystemExit(run_apart(home / 'repo/work', [], act))\n"
    )
    root = Path(__file__).resolve().parents[2]
    return subprocess.Popen(
        [*within, sys.executable, "-c", code], cwd=root, text=True, stdout=subprocess.PIPE
    )


def _began(run: subprocess.Popen[str]) -> None:
    assert run.stdout is not None
    assert run.stdout.readline() == "began\n"


WAITING = "print('began', flush=True); time.sleep(300)"


def test_a_stopped_run_leaves_nothing(home: Path) -> None:
    before = _seen(home)
    run = _start(home, WAITING)
    _began(run)
    run.terminate()
    assert run.wait(timeout=30) == 128 + signal.SIGTERM
    assert os.listdir(home / "repo/work") == []
    assert _seen(home) == before


def test_a_killed_run_is_cleared_at_the_next_start(home: Path) -> None:
    before = _seen(home)
    run = _start(home, WAITING)
    _began(run)
    run.kill()
    run.wait(timeout=30)
    time.sleep(0.2)
    assert os.listdir(home / "repo/work") != []
    assert run_apart(home / "repo/work", [], lambda _: 0) == 0
    assert os.listdir(home / "repo/work") == []
    assert _seen(home) == before


def test_a_mount_inside_a_folder_is_read_and_kept_apart(home: Path) -> None:
    disc = home / ".local/disc"
    disc.mkdir()
    before = _seen(home)
    mounted = f'mount -t tmpfs none {disc} && echo theirs > {disc}/title && exec "$@"'
    own = ("unshare", "--user", "--map-current-user", "--keep-caps", "--mount")
    play = (
        f"disc = pathlib.Path({str(disc)!r}); print((disc / 'title').read_text().strip()); "
        "(disc / 'title').write_text('run'); print((disc / 'title').read_text())"
    )
    run = _start(home, play, (*own, "sh", "-c", mounted, "sh"))
    assert run.communicate(timeout=60)[0] == "theirs\nrun\n"
    assert _seen(home) == before
