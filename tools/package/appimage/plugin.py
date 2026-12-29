"""A program plugin for Linux: one file that needs only what every desktop has."""

from collections.abc import Mapping
from pathlib import Path

from tools.check import process
from tools.package.appimage import bundle, config

SYSTEM = f"linux-{config.ARCH}"


def finish(program: Path, env: Mapping[str, str]) -> None:
    process.run(["strip", program], env)
    if missing := set(bundle.needed(program, env)) - bundle.HOST_PROVIDED:
        raise RuntimeError(f"{program.name} needs {', '.join(sorted(missing))}")
    if (newest := bundle.max_glibc(program, env)) > config.GLIBC_FLOOR:
        raise RuntimeError(f"{program.name} needs glibc {newest[0]}.{newest[1]}")
