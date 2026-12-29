"""A program plugin for macOS: its executable with vcpkg's dylibs it links beside it, where its
rpath looks (plugins/epic/CMakeLists.txt), each signed ad hoc."""

import shutil
from collections.abc import Mapping
from pathlib import Path

from tools.check import process
from tools.package.macos import bundle, config

SYSTEM = f"macos-{config.ARCH}"


def finish_from(libraries: Path, program: Path, env: Mapping[str, str]) -> None:
    """Copies what `program` links from `libraries`, followed to the end, and signs it all."""
    pending = [program]
    carried = [program]
    while pending:
        binary = pending.pop()
        for name in bundle.linked(binary, env):
            if name.startswith(bundle.SYSTEM_PREFIXES):
                continue
            leaf = name.removeprefix("@rpath/")
            if leaf == name or "/" in leaf or not (libraries / leaf).is_file():
                raise RuntimeError(f"{binary.name} links {name}, which a player's Mac lacks")
            beside = program.parent / leaf
            if beside not in carried:
                shutil.copy2((libraries / leaf).resolve(), beside)
                carried.append(beside)
                pending.append(beside)
    # The program last, as its libraries are part of what it runs.
    for binary in reversed(carried):
        process.run(["codesign", "--force", "--sign", "-", "--timestamp=none", binary], env)
