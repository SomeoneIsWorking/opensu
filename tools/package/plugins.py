"""The program plugins openSU builds, each packed as a zip for the plugins' repository.

What a program needs beside it differs by system: tools/package/appimage/plugin.py,
tools/package/windows/plugin.py and tools/package/macos/plugin.py say.
"""

import json
import shutil
import subprocess
import zipfile
from collections.abc import Callable, Mapping
from pathlib import Path

from tools.checkout import REPO
from tools.download import sha256_file

# Each plugin's CMake target, and the folder in the build tree its program and manifest are in.
PLUGINS = {"opensu_epic_plugin": Path("plugins", "epic", "epic")}

# Puts what `program` needs beside it and makes it ready for a player; refuses one that needs what
# a player's system may not have.
Finish = Callable[[Path, Mapping[str, str]], None]


def _starts(staged: Path, manifest: dict, program: str, scratch: Path,
            env: Mapping[str, str]) -> None:  # fmt: skip
    """Greets the packed program as openSU does, and refuses one that does not answer."""
    data = scratch / "plugin-data"
    shutil.rmtree(data, ignore_errors=True)
    data.mkdir(parents=True)
    greeting = {"id": 1, "request": "hello", "params": {"contracts": [manifest["contract"]]}}
    with subprocess.Popen([staged / program, data], env=dict(env), stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, encoding="utf-8") as run:  # fmt: skip
        assert run.stdin is not None and run.stdout is not None
        try:
            run.stdin.write(json.dumps(greeting) + "\n")
            run.stdin.flush()
            answer = run.stdout.readline()
            run.stdin.close()
            status = run.wait(timeout=60)
        finally:
            run.kill()
    told = json.loads(answer or "{}").get("result", {})
    if status != 0 or (told.get("id"), told.get("version")) != (manifest["id"],
                                                                manifest["version"]):  # fmt: skip
        raise RuntimeError(f"{program} answers {answer!r} and exits {status}")


def pack(cmake_dir: Path, scratch: Path, out: Path, system: str, finish: Finish,
         env: Mapping[str, str]) -> list[Path]:  # fmt: skip
    """`opensu-plugin-<id>-<version>-<system>.zip` and its .sha256 for each plugin, in `out`;
    `system` as a manifest names it, with the processor ("linux-x86_64")."""
    out.mkdir(parents=True, exist_ok=True)
    packed = []
    for folder in PLUGINS.values():
        manifest = json.loads((cmake_dir / folder / "plugin.json").read_text(encoding="utf-8"))
        program = manifest["program"][system.partition("-")[0]][0]
        staged = scratch / "plugins" / manifest["id"]
        shutil.rmtree(staged, ignore_errors=True)
        staged.mkdir(parents=True)
        for name in ("plugin.json", program):
            shutil.copy2(cmake_dir / folder / name, staged / name)
        shutil.copy2(REPO / "LICENSE", staged / "LICENSE.txt")
        finish(staged / program, env)
        _starts(staged, manifest, program, scratch, env)
        target = out / f"opensu-plugin-{manifest['id']}-{manifest['version']}-{system}.zip"
        with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
            for file in sorted(staged.iterdir()):
                archive.write(file, file.name)
        target.with_name(target.name + ".sha256").write_text(
            f"{sha256_file(target)}  {target.name}\n", newline="\n"
        )
        packed.append(target)
    return packed
