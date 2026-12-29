"""The program plugins openSU builds, each packed as a zip for the plugins' repository."""

import json
import shutil
import zipfile
from collections.abc import Mapping
from pathlib import Path

from tools.check import process
from tools.checkout import REPO
from tools.download import sha256_file
from tools.package.appimage import bundle, config

# Each plugin's CMake target, and the folder in the build tree that is the whole plugin.
PLUGINS = {"opensu_epic_plugin": Path("plugins", "epic", "epic")}
SYSTEM = f"linux-{config.ARCH}"


def _check(program: Path, env: Mapping[str, str]) -> None:
    """Refuses a program that needs what a player's system may not have."""
    if missing := set(bundle.needed(program, env)) - bundle.HOST_PROVIDED:
        raise RuntimeError(f"{program.name} needs {', '.join(sorted(missing))}")
    if (newest := bundle.max_glibc(program, env)) > config.GLIBC_FLOOR:
        raise RuntimeError(f"{program.name} needs glibc {newest[0]}.{newest[1]}")


def pack(cmake_dir: Path, scratch: Path, out: Path, env: Mapping[str, str]) -> list[Path]:
    """`opensu-plugin-<id>-<version>-<system>.zip` and its .sha256 for each plugin, in `out`."""
    out.mkdir(parents=True, exist_ok=True)
    packed = []
    for folder in PLUGINS.values():
        manifest = json.loads((cmake_dir / folder / "plugin.json").read_text())
        staged = scratch / "plugins" / manifest["id"]
        shutil.rmtree(staged, ignore_errors=True)
        shutil.copytree(cmake_dir / folder, staged)
        shutil.copy2(REPO / "LICENSE", staged / "LICENSE.txt")
        for program in bundle.elf_files(staged):
            process.run(["strip", program], env)
            _check(program, env)
        target = out / f"opensu-plugin-{manifest['id']}-{manifest['version']}-{SYSTEM}.zip"
        with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
            for file in sorted(staged.iterdir()):
                archive.write(file, file.name)
        target.with_name(target.name + ".sha256").write_text(
            f"{sha256_file(target)}  {target.name}\n"
        )
        packed.append(target)
    return packed
