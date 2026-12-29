"""A scene's frames at the full rate: the built-in runner hidden, with a home of its own, writing
every frame it runs (`--frame-pngs`)."""

import os
import shutil
import subprocess
from pathlib import Path

from tools.framegen_quality.scenes import Scene

WIDTH = 1280
HEIGHT = 720


def _environment(home: Path) -> dict[str, str]:
    keep = {
        k: os.environ[k]
        for k in ("DISPLAY", "XAUTHORITY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR", "PATH")
        if k in os.environ
    }
    return {
        **keep,
        "HOME": str(home),
        "XDG_CONFIG_HOME": str(home / ".config"),
        "XDG_DATA_HOME": str(home / ".local" / "share"),
        "XDG_CACHE_HOME": str(home / ".cache"),
        "XDG_STATE_HOME": str(home / ".local" / "state"),
        "DISABLE_LSFG": "1",
        "OPENSU_WIDTH": str(WIDTH),
        "OPENSU_HEIGHT": str(HEIGHT),
    }


def record(scene: Scene, runner: Path, into: Path) -> Path:
    """The scene's frames in `into/frames`, numbered from 0; the runner's log beside them."""
    if into.exists():
        shutil.rmtree(into)
    raw = into / "raw"
    raw.mkdir(parents=True)
    home = into / "home"
    home.mkdir()
    total = scene.skip + scene.frames
    command = [str(runner), "--hidden", "--core", str(scene.core), "--saves", str(home / "saves")]
    for option in scene.options:
        command += ["--option", option]
    command += ["--frames", str(total), "--frame-pngs", str(raw), str(scene.rom)]
    with (into / "runner.log").open("wb") as log:
        process = subprocess.Popen(
            command, env=_environment(home), stdout=log, stderr=subprocess.STDOUT
        )
        code = process.wait()
    if code != 0:
        raise SystemExit(f"{scene.name}: the runner exited {code}, see {into / 'runner.log'}")
    frames = into / "frames"
    frames.mkdir()
    for number in range(scene.frames):
        source = raw / f"{scene.skip + 1 + number:06}.png"
        if not source.is_file():
            raise SystemExit(f"{scene.name}: the runner wrote no {source.name}")
        source.rename(frames / f"{number:06}.png")
    shutil.rmtree(raw)
    return frames
