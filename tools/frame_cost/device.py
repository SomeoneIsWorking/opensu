"""Measures a game's frames at a known spot on an openSU device.

`uv run --frozen python -m tools.frame_cost` with:

  SPOT --host H --out DIR            one start of the game (`spots/<name>.json`), into DIR/a1
  SPOT --host H --out DIR --b FILES  starts in the order A B B A, B with those files in the game,
                                     which may add to its own

`on_device.py` is the half that runs there. The Vulkan layer and the reports are re-harness'
`frame_cost.py`: `frame_cost.py hotspots DIR/a1`, `frame_cost.py compare --a RUN.. --b RUN..`. Exit
status 2: the run was refused or gave way.
"""

from __future__ import annotations

import argparse
import json
import shlex
import shutil
import subprocess
import sys
import time
from contextlib import contextmanager
from pathlib import Path

HERE = Path(__file__).resolve().parent
JOB = ".cache/frame-cost-job"
WORK = ".cache/frame-cost"
PLACED = "placed"
RESERVED = "agents/opensu/frame-cost"
START_MINUTES = 14


class Refused(Exception):
    """The device cannot be measured now; the text says why."""


def layer() -> Path:
    """The folder of the shared tool's layer, built if need be."""
    tool = shutil.which("frame_cost.py")
    if tool is None:
        raise Refused("frame_cost.py is not on PATH: re-harness' tools/install_skills.py links it")
    built = subprocess.run([tool, "build"], stdout=subprocess.PIPE, text=True)
    if built.returncode != 0:
        raise Refused("the layer was not built")
    return Path(built.stdout.strip())


def ssh(host: str, command: str) -> str:
    return subprocess.run(
        ["ssh", host, command], check=True, capture_output=True, text=True, stdin=subprocess.DEVNULL
    ).stdout


@contextmanager
def reserved(queue: str | None):
    """Nothing else of the agents' runs on the device meanwhile."""
    if queue is None:
        yield
        return
    held, wanted = f"{RESERVED}.held", f"{RESERVED}.wanted"
    ssh(queue, f"rm -f {held}; touch {wanted}")
    hold = (
        f"[ -e {wanted} ] && touch {held}; "
        f"for i in $(seq {START_MINUTES * 60}); do [ -e {wanted} ] || break; sleep 1; done; "
        f"rm -f {held}"
    )
    turn = "python3 agents/turn.py --alone --jobs 4 --memory 4000 opensu bash -c "
    # The reservation ends with this connection's stdin, so with this program too, be it held or
    # still waiting for its turn.
    watch = (
        f"{turn}{shlex.quote(hold)} </dev/null & turn=$!; "
        f"(cat >/dev/null; rm -f {wanted}; [ -e {held} ] || kill $turn) <&3 & wait $turn"
    )
    holder = subprocess.Popen(["ssh", queue, "exec 3<&0; " + watch], stdin=subprocess.PIPE)
    try:
        while True:
            if ssh(queue, f"ls {held} 2>/dev/null || true").strip():
                break
            if holder.poll() is not None:
                raise Refused("the device's queue gave no turn")
            time.sleep(2)
        yield
    finally:
        holder.stdin.close()
        holder.wait(30)


def forget(host: str) -> None:
    folders = f"[str(pathlib.Path.home() / f) for f in ('{JOB}', '{WORK}')]"
    code = f"import pathlib, shutil; [shutil.rmtree(f, ignore_errors=True) for f in {folders}]"
    ssh(host, f"python3 -c {shlex.quote(code)}")


def start(host: str, spot: dict, build: Path, files: Path | None, lines: list[str], out: Path):
    """One start of the game; its batches at the spot, pictures and shaders land in `out`."""
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    forget(host)
    ssh(host, f"mkdir -p {JOB}")
    settings = out / "settings"
    settings.write_text("\n".join([f"program={spot['program']}", *lines]) + "\n")
    sent = [
        settings,
        HERE / "on_device.py",
        build / "libframe_cost.so",
        build / "frame_cost.json",
    ]
    placed = {}
    subprocess.run(["rsync", "-a", *map(str, sent), f"{host}:{JOB}/"], check=True)
    if files:
        subprocess.run(["rsync", "-a", f"{files}/", f"{host}:{JOB}/{PLACED}/"], check=True)
        names = [file.relative_to(files) for file in sorted(files.rglob("*")) if file.is_file()]
        placed = {f"{spot['data']}/{name}": f"{PLACED}/{name}" for name in names}
    job = {key: spot[key] for key in ("game", "program", "saves", "steps")} | {"files": placed}
    run = subprocess.Popen(
        ["ssh", host, f"python3 {JOB}/on_device.py"], stdin=subprocess.PIPE, text=True
    )
    run.stdin.write(json.dumps(job) + "\n")
    run.stdin.flush()
    ended = run.wait()
    subprocess.run(["rsync", "-a", f"{host}:{WORK}/", f"{out}/"], check=False)
    forget(host)
    if ended != 0:
        raise Refused(f"the run on {host} ended with {ended}")
    (out / "batches.jsonl").rename(out / "all-batches.jsonl")
    (out / "measured.jsonl").rename(out / "batches.jsonl")


def measure(args: argparse.Namespace) -> None:
    spot = json.loads((HERE / "spots" / f"{args.spot}.json").read_text())
    build = layer()
    lines = [f"batch={spot['batch']}", *args.set]
    order = ["A"]
    if args.b:
        order = [v for i in range(args.pairs) for v in ("AB" if i % 2 == 0 else "BA")]
    print(f"{len(order)} starts of {args.spot}, up to {START_MINUTES} minutes each", flush=True)
    for number, variant in enumerate(order, 1):
        files = args.b if variant == "B" else None
        # Every start cools and settles by itself, so other jobs may run between two.
        with reserved(args.queue):
            start(args.host, spot, build, files, lines, args.out / f"{variant.lower()}{number}")


def main() -> None:
    parser = argparse.ArgumentParser(
        prog="python -m tools.frame_cost",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("spot")
    parser.add_argument("--host", required=True, help="the player's account there, for ssh")
    parser.add_argument("--queue", help="the agents' account there, whose queue is reserved")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--b", type=Path, help="files for B, laid out as in the game's data folder")
    parser.add_argument("--pairs", type=int, default=2, help="starts of each variant")
    parser.add_argument("--set", action="append", default=[], help="a line of the layer's settings")
    try:
        measure(parser.parse_args())
    except Refused as refused:
        print(f"refused: {refused}", file=sys.stderr)
        raise SystemExit(2) from None
