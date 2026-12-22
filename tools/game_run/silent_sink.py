"""A PulseAudio sink nobody hears, for a hidden run's game."""

import subprocess
from collections.abc import Iterator
from contextlib import contextmanager

NAME = "opensu-game-run"


@contextmanager
def silent_sink() -> Iterator[str]:
    """The sink's name while it exists."""
    made = subprocess.run(
        ["pactl", "load-module", "module-null-sink", f"sink_name={NAME}"],
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()
    try:
        yield NAME
    finally:
        subprocess.run(["pactl", "unload-module", made], check=True)
