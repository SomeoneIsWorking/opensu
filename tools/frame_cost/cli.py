"""Command line: `uv run --frozen python -m tools.frame_cost <step>`.

  build                        builds the Vulkan layer into build/frame_cost
  hotspots RUN                 what limits the frame in RUN, and its costs by share
  compare --a RUN.. --b RUN..  whether B costs less than A, over two or more runs of each
  device SPOT --host H         measures at SPOT (`spots/<name>.json`) on an openSU device:
                               one start, or with --b FILES starts in the order A B B A
  switched RUN                 the same from one run that took turns between A and B

  names RUN --data DIR         names a Unity game's compute shaders into RUN/names.json, from the
                               game's data folder (`uv run --frozen --group unity`)

RUN is the folder a run's layer wrote `batches.jsonl` into; `names.json` beside it, where there is
one, gives works their readable names. Exit status 2: the runs cannot answer the question.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

from tools.frame_cost import batches, compare, device, hotspots, unity_names

HERE = Path(__file__).resolve().parent
BUILD = HERE.parents[1] / "build" / "frame_cost"


def build() -> None:
    subprocess.run(
        ["cmake", "-S", HERE / "layer", "-B", BUILD, "-G", "Ninja", "-DCMAKE_CXX_COMPILER=clang++"],
        check=True,
    )
    subprocess.run(["cmake", "--build", BUILD], check=True)
    shutil.copy(HERE / "layer" / "frame_cost.json", BUILD)


def names(folder: Path) -> dict[str, str]:
    file = folder / "names.json"
    return json.loads(file.read_text()) if file.exists() else {}


def main() -> None:
    parser = argparse.ArgumentParser(
        prog="python -m tools.frame_cost",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    steps = parser.add_subparsers(dest="step", required=True)
    steps.add_parser("build")
    for step in ("hotspots", "switched"):
        one = steps.add_parser(step)
        one.add_argument("run", type=Path)
        one.add_argument("--last", type=int, help="only the last N batches")
    two = steps.add_parser("compare")
    two.add_argument("--a", type=Path, nargs="+", required=True)
    two.add_argument("--b", type=Path, nargs="+", required=True)
    two.add_argument("--last", type=int, help="only the last N batches of each run")
    named = steps.add_parser("names")
    named.add_argument("run", type=Path)
    named.add_argument("--data", type=Path, required=True)
    there = steps.add_parser("device")
    there.add_argument("spot")
    there.add_argument("--host", required=True, help="the player's account there, for ssh")
    there.add_argument("--queue", help="the agents' account there, whose queue is reserved")
    there.add_argument("--out", type=Path, required=True)
    there.add_argument("--b", type=Path, help="a folder of the game's files as B has them")
    there.add_argument("--pairs", type=int, default=2, help="starts of each variant")
    there.add_argument("--set", action="append", default=[], help="a line for the layer's settings")
    args = parser.parse_args()

    def read(folder: Path) -> batches.Run:
        return batches.read(folder / "batches.jsonl", folder.name, args.last)

    try:
        if args.step == "build":
            build()
        elif args.step == "device":
            device.measure(args, BUILD)
        elif args.step == "names":
            found = unity_names.names(args.data, args.run / "shaders")
            (args.run / "names.json").write_text(json.dumps(found, indent=1) + "\n")
            print(f"{len(found)} shaders named")
        elif args.step == "hotspots":
            print(hotspots.text(read(args.run), names(args.run)))
        elif args.step == "switched":
            found = compare.of_switched(read(args.run))
            print(compare.text(found, names(args.run)))
        else:
            found = compare.of_runs([read(f) for f in args.a], [read(f) for f in args.b])
            print(compare.text(found, names(args.a[0])))
    except compare.Refused as refused:
        print(f"refused: {refused}", file=sys.stderr)
        raise SystemExit(2) from None
