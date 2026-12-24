"""Counts the frames openSU's stage link gets from a private, hidden Gamescope.

Starts Gamescope headless with one window and links to it several times (tests/stream/stage_frames).
Each link to a window that never redraws must get at least one frame, and the first one, held while
the link asks for another size, must keep its memory. Prints one line per Gamescope and exits 1 when
a link got no frame or lost the memory of the one it held.
"""

import argparse
import os
import shlex
import subprocess
import sys
import time
from pathlib import Path


def run(
    gamescope: Path, probe: Path, client: str, links: int, settle: float, between: float
) -> list[tuple[int, ...]]:
    """Each link's frames, those after it asked for another size, and 1 when the first kept its
    memory, from a new Gamescope showing `client`."""
    ready, tell = os.pipe()
    stage = subprocess.Popen(
        [
            gamescope,
            "--backend",
            "headless",
            "-W",
            "1280",
            "-H",
            "720",
            "-r",
            "60",
            "--ready-fd",
            f"/proc/self/fd/{tell}",
            "--",
            *shlex.split(client),
        ],
        pass_fds=(tell,),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    os.close(tell)
    try:
        with os.fdopen(ready) as line:
            display = line.readline().split()
        if len(display) < 2:
            raise RuntimeError("Gamescope did not start")
        time.sleep(settle)
        socket = Path(os.environ["XDG_RUNTIME_DIR"]) / display[1]
        counts = []
        for link in range(links):
            time.sleep(between if link else 0)
            counted = subprocess.run(
                [probe, socket, "700"], capture_output=True, text=True, check=True
            )
            counts.append(tuple(int(count) for count in counted.stdout.split()[-3:]))
        return counts
    finally:
        stage.terminate()
        stage.wait()


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("gamescope", type=Path, help="the Gamescope to run")
    parser.add_argument("probe", type=Path, help="the built stage_frames")
    parser.add_argument(
        "--client", default="xmessage -geometry 464x406 still", help="the window's command"
    )
    parser.add_argument("--links", type=int, default=5, help="links made to each Gamescope")
    parser.add_argument("--stages", type=int, default=3, help="Gamescopes started")
    parser.add_argument(
        "--settle", type=float, default=2.0, help="seconds between the start and the first link"
    )
    parser.add_argument(
        "--between", type=float, default=0.0, help="seconds between one link's end and the next"
    )
    options = parser.parse_args()
    missed = 0
    lost = 0
    for stage in range(options.stages):
        counts = run(
            options.gamescope,
            options.probe,
            options.client,
            options.links,
            options.settle,
            options.between,
        )
        missed += sum(min(count[:2]) == 0 for count in counts)
        lost += sum(count[2] == 0 for count in counts)
        print(f"Gamescope {stage}: {counts}", flush=True)
    print("every link got a frame" if missed == 0 else f"{missed} links got no frame")
    print("every held frame kept its memory" if lost == 0 else f"{lost} held frames lost it")
    return 1 if missed or lost else 0


if __name__ == "__main__":
    sys.exit(main())
