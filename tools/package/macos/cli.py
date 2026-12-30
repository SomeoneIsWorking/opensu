"""Command line: `uv run --frozen python -m tools.package macos [--version V] [--build-dir D]
[--pyrowave M]`.

Builds the macOS tree in D (the `tools.check --platform macos` tree, default build/macos-ci) with
the release's version, with or without PyroWave (`--pyrowave off`: remote play decodes the hardware
codecs alone), installs it into openSU.app, draws its icon, carries its dylibs, MoltenVK and
fumarole, signs it ad hoc and zips it with its .sha256 into D/package/out, and beside it each
program plugin as a zip for the plugins' repository, started once (tools/package/plugins.py). Then
it unpacks the app and has it print its help, draw a frame (D/package/smoke/frame.png), log to
~/Library/Logs/openSU when it has no stderr, and its runner draw a fake core's frame
(D/package/smoke/runner.png) on the Mac's Metal device.
"""

import argparse
import subprocess
from functools import partial
from pathlib import Path

from tools.check import cmake, deps, macos, process
from tools.checkout import REPO
from tools.package import plugins
from tools.package.macos import bundle, config, plugin, smoke


def default_version() -> str:
    described = subprocess.run(
        ["git", "-C", str(REPO), "describe", "--tags", "--always", "--dirty"],
        capture_output=True, text=True, check=True,
    ).stdout.strip()  # fmt: skip
    return described.removeprefix("v")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="tools.package macos", description=__doc__,
        formatter_class=argparse.RawTextHelpFormatter,
    )  # fmt: skip
    parser.add_argument("--version", default="", help="version in the file name (git describe)")
    parser.add_argument("--build-dir", default=str(REPO / "build" / "macos-ci"))
    parser.add_argument(
        "--pyrowave", choices=cmake.PYROWAVE_MODES, default="on",
        help="on builds and carries PyroWave (default); off leaves it out",
    )  # fmt: skip
    args = parser.parse_args(argv)
    macos.require_host()
    version = args.version or default_version()
    build_dir = Path(args.build_dir).resolve()
    plan = cmake.Plan(
        build_dir=build_dir,
        deps=deps.Deps(build_dir / "deps"),
        platform="macos",
        pyrowave=args.pyrowave,
        build_type="RelWithDebInfo",
        defines=(f"-DOPENSU_VERSION={version}",),
    )
    layout = config.Layout(plan.build_dir)
    env = macos.environment(plan.build_dir, process.build_environment(plan.scratch))
    cmake.configure(plan, env)
    cmake.build(plan, env)
    packed = bundle.pack(plan, layout, version, env)
    print(f"app: {packed}", flush=True)
    for added in plugins.pack(
        plan.cmake_dir, layout.root, layout.out, plugin.SYSTEM,
        partial(plugin.finish_from, layout.libraries), env,
    ):  # fmt: skip
        print(f"plugin: {added}", flush=True)
    frame = smoke.run(layout, packed, env)
    print(f"smoke: ok, frame {frame}", flush=True)
    return 0
