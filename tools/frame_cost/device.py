"""Measures a game at a known spot on an openSU device: the caller's half of `on_device.py`."""

from __future__ import annotations

import json
import shlex
import shutil
import subprocess
import time
from contextlib import contextmanager
from pathlib import Path

from tools.frame_cost.compare import Refused

HERE = Path(__file__).resolve().parent
JOB = ".cache/frame-cost-job"
WORK = ".cache/frame-cost"
RESERVED = "agents/opensu/frame-cost"
START_MINUTES = 14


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
    wait = f"timeout {START_MINUTES * 60} cat >/dev/null"
    hold = f"touch {RESERVED}.held; {wait}; rm -f {RESERVED}.held"
    ssh(queue, f"rm -f {RESERVED}.held")
    turn = "python3 agents/turn.py --alone --jobs 4 --memory 4000 opensu bash -c "
    # Held until this connection's stdin closes, so it ends with this program too.
    holder = subprocess.Popen(["ssh", queue, turn + shlex.quote(hold)], stdin=subprocess.PIPE)
    try:
        while True:
            if ssh(queue, f"ls {RESERVED}.held 2>/dev/null || true").strip():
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
    for file in sorted(files.iterdir()) if files else []:
        sent.append(file)
        placed[f"{spot['data']}/{file.name}"] = file.name
    subprocess.run(["rsync", "-a", *map(str, sent), f"{host}:{JOB}/"], check=True)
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


def measure(args, build: Path) -> None:
    spot = json.loads((HERE / "spots" / f"{args.spot}.json").read_text())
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
