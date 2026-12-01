"""The pinned third-party code (PyroWave with Granite, librashader, the Gamescope and SDL forks
on Linux) in a shared prefix outside every build tree: cmake/thirdparty built once per revision,
toolchain and build image, which Painted Wall trees find through `CMAKE_PREFIX_PATH`.

A prefix is named for the platform and a digest of what decides its contents: cmake/thirdparty,
cmake/ThirdParty.cmake (the pins) and cmake/toolchains, the toolchain's CMake arguments, the build
image it is built in (Linux), each compiler's `--version` and `rustc -vV`. It is built in a
directory of its own beside it and moved into place whole, so a reader never sees half of one and
two builds of the same one cannot mix. Every prefix under a root takes its sources from the root's
`sources/`, where each pinned commit is fetched once.
"""

import hashlib
import os
import shutil
import stat
import subprocess
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from tools.check import process
from tools.checkout import REPO

SOURCE = REPO / "cmake" / "thirdparty"
PINS = REPO / "cmake" / "ThirdParty.cmake"
TOOLCHAINS = REPO / "cmake" / "toolchains"
# Under HOME, so a build container whose HOME is elsewhere can mount the host's root there.
ROOT_IN_HOME = Path(".local", "share", "paintedwall-thirdparty")
DEFAULT_ROOT = Path.home() / ROOT_IN_HOME
# Pinned sources fetched once for every prefix under a root (cmake/thirdparty/PinnedSource.cmake).
SOURCES = "sources"
# Written last, so its presence says the prefix is whole.
COMPLETE = "complete.txt"
# The build image a Linux step runs in names itself here (tools/check/container.py, the AppImage's).
IMAGE_VARIABLE = "PAINTEDWALL_BUILD_IMAGE"


@dataclass(frozen=True)
class Toolchain:
    """What a prefix is built with: the platform, the CMake arguments naming the compilers or
    toolchain file, the compilers whose versions it depends on and the build image it is built in
    (empty where there is none)."""

    platform: str
    arguments: Sequence[str]
    compilers: Sequence[str] = ()
    image: str = ""


def _version(command: Sequence[str], env: Mapping[str, str]) -> str:
    """`command`'s output, or the reason it has none; a missing tool fails later, in the build."""
    try:
        result = subprocess.run(
            list(command), env=dict(env), capture_output=True, text=True, check=False
        )
    except OSError as error:
        return f"{command[0]}: {error.strerror}"
    return result.stdout + result.stderr


def _remove(path: Path) -> None:
    """`path` and everything in it, read-only files included (git's packs on Windows)."""
    for item in path.rglob("*"):
        if item.is_file() and not item.is_symlink():
            item.chmod(item.stat().st_mode | stat.S_IWRITE)
    shutil.rmtree(path)


def identity(toolchain: Toolchain, env: Mapping[str, str]) -> str:
    """Everything a prefix's contents depend on, one item per line."""
    # Paths into the checkout are named relative to it, so every checkout shares one prefix.
    arguments = [arg.replace(str(REPO), "<checkout>") for arg in toolchain.arguments]
    lines = [f"platform {toolchain.platform}", *(f"argument {arg}" for arg in arguments)]
    if toolchain.image:
        lines.append(f"image {toolchain.image}")
    files = [PINS, *(p for d in (SOURCE, TOOLCHAINS) for p in d.rglob("*") if p.is_file())]
    for path in sorted(files):
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        lines.append(f"file {path.relative_to(REPO).as_posix()} {digest}")
    for compiler in toolchain.compilers:
        lines.append(f"compiler {compiler}: {_version([compiler, '--version'], env).strip()}")
    lines.append(f"rustc: {_version(['rustc', '-vV'], env).strip()}")
    return "\n".join(lines) + "\n"


def prefix(toolchain: Toolchain, env: Mapping[str, str], root: Path = DEFAULT_ROOT) -> Path:
    """The prefix `toolchain` builds, whether or not it is built yet."""
    digest = hashlib.sha256(identity(toolchain, env).encode()).hexdigest()[:16]
    return root / f"{toolchain.platform}-{digest}"


def require(toolchain: Toolchain, env: Mapping[str, str], root: Path = DEFAULT_ROOT) -> Path:
    """The built prefix; refused when `deps` has not built it."""
    path = prefix(toolchain, env, root)
    if not (path / COMPLETE).is_file():
        raise RuntimeError(f"no third-party prefix at {path}; `tools.check deps` builds it")
    return path


def ensure(
    toolchain: Toolchain, env: Mapping[str, str], jobs: int, root: Path = DEFAULT_ROOT
) -> Path:
    """The prefix for `toolchain`, built first when it is missing, with `jobs` compilers at once
    (the Gamescope fork's ninja included)."""
    path = prefix(toolchain, env, root)
    if (path / COMPLETE).is_file():
        print(f"+ third-party prefix {path} (built)", flush=True)
        return path
    work = root / f"{path.name}.{os.getpid()}"
    build_dir = work / "build"
    stage = work / "prefix"
    if work.exists():
        _remove(work)
    build_env = {**env, "CARGO_BUILD_JOBS": str(jobs)}
    process.run(
        [
            "cmake", "-S", SOURCE, "-B", build_dir, "-G", "Ninja",
            "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={stage}",
            f"-DPAINTEDWALL_GAMESCOPE_JOBS={jobs}", f"-DPAINTEDWALL_SOURCE_CACHE={root / SOURCES}",
            *toolchain.arguments,
        ],
        build_env,
    )  # fmt: skip
    process.run(["cmake", "--build", build_dir, "--parallel", str(jobs)], build_env)
    process.run(["cmake", "--install", build_dir], build_env)
    (stage / COMPLETE).write_text(identity(toolchain, env))
    try:
        stage.rename(path)
    except OSError:
        # Another build of the same prefix finished first; its copy is the same.
        if not (path / COMPLETE).is_file():
            raise
    _remove(work)
    print(f"+ third-party prefix {path}", flush=True)
    return path
