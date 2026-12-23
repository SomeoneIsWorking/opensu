"""A PulseAudio sink nobody hears, for a hidden run's game, and what was played to it."""

import array
import math
import subprocess
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

NAME = "opensu-game-run"
RATE = 8000
FULL_SCALE = 32768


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


def playing_to(sink: str) -> dict[str, str]:
    """The environment that sends a program's sound to `sink`."""
    return {"PULSE_SINK": sink, "PIPEWIRE_NODE": sink}


@contextmanager
def recorded(sink: str, out: Path) -> Iterator[None]:
    """Records what `sink` plays to `out`, as mono 16-bit samples at `RATE`."""
    command = ["parec", "-d", f"{sink}.monitor", "--raw", "--format=s16le", "--channels=1"]
    with out.open("wb") as raw:
        recorder = subprocess.Popen([*command, f"--rate={RATE}"], stdout=raw)
        try:
            yield
        finally:
            recorder.terminate()
            recorder.wait(timeout=10)


def loudness(recording: Path) -> str:
    """The recording's peak and how much of it was audible, in words."""
    raw = recording.read_bytes()
    samples = array.array("h", raw[: len(raw) // 2 * 2])
    peak = max((abs(sample) for sample in samples), default=0)
    if peak == 0:
        return "silent"
    # A tenth of a second counts as heard from -60 dB of full scale.
    step = RATE // 10
    parts = [samples[at : at + step] for at in range(0, len(samples), step)]
    heard = sum(max(map(abs, part)) > FULL_SCALE / 1000 for part in parts)
    level = 20 * math.log10(peak / FULL_SCALE)
    return f"peak {level:.1f} dBFS, heard for {heard / 10:.1f} of {len(parts) / 10:.1f} s"
