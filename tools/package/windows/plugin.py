"""A program plugin for Windows: its executable with the DLLs it imports beside it, taken from the
installer's stage, which has vcpkg's and Visual Studio's C++ runtime."""

import re
import shutil
from collections.abc import Mapping
from pathlib import Path

from tools.check import process
from tools.package.windows import config

SYSTEM = f"windows-{config.ARCH}"
# What every Windows 10 has; any other DLL has to come with the plugin.
WINDOWS_HAS = frozenset(
    {
        "advapi32.dll", "bcrypt.dll", "crypt32.dll", "gdi32.dll", "iphlpapi.dll", "kernel32.dll",
        "ncrypt.dll", "normaliz.dll", "ntdll.dll", "ole32.dll", "secur32.dll", "shell32.dll",
        "user32.dll", "wldap32.dll", "ws2_32.dll",
    }
)  # fmt: skip
IMPORTED = re.compile(r"^\s+(\S+\.dll)\s*$", re.IGNORECASE | re.MULTILINE)


def imports(binary: Path, env: Mapping[str, str]) -> list[str]:
    """The DLLs `binary` loads at its start, as `dumpbin` lists them."""
    # Windows looks for a program on this process's PATH, not on the one in `env`.
    dumpbin = shutil.which("dumpbin", path=env.get("PATH"))
    if dumpbin is None:
        raise RuntimeError("Visual Studio's dumpbin is not on PATH")
    listing = process.output([dumpbin, "/nologo", "/dependents", binary], env)
    return [name.lower() for name in IMPORTED.findall(listing)]


def finish_from(stage: Path, program: Path, env: Mapping[str, str]) -> None:
    """Copies what `program` needs from the stage's `bin`, followed to the end."""
    shipped = {file.name.lower(): file for file in (stage / "bin").glob("*.dll")}
    pending = [program]
    seen: set[str] = set()
    while pending:
        binary = pending.pop()
        for name in imports(binary, env):
            if name in seen or name in WINDOWS_HAS or name.startswith("api-ms-win-"):
                continue
            seen.add(name)
            if name not in shipped:
                raise RuntimeError(f"{binary.name} needs {name}, which a player's Windows lacks")
            pending.append(Path(shutil.copy2(shipped[name], program.parent)))
