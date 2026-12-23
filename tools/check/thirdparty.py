"""The pinned third-party code (PyroWave with Granite, librashader, Opus on Android, the Gamescope,
xdg-dbus-proxy and SDL forks on Linux, Gamescope's frame generation library, libzt), each in a
prefix of its own outside every build tree: one cmake/thirdparty component built once per
revision, toolchain and build image, which openSU trees find through `CMAKE_PREFIX_PATH`.

A component's prefix is named for the platform, the component and a digest of what decides its
contents: its own cmake/thirdparty file with the shared CMakeLists.txt and PinnedSource.cmake, its
own pins in cmake/ThirdParty.cmake, cmake/toolchains, the toolchain's CMake arguments, the build
image it is built in (Linux), each compiler's `--version` and, for librashader, `rustc -vV`. So a
pin bump rebuilds only the components it names. Each is built in a directory of its own beside
it and moved into place whole, so a reader never sees half of one and two builds of the same one
cannot mix. Every prefix under a root takes its sources from the root's `sources/`, where each
pinned commit is fetched once.

A prefix is marked each time a tree asks for it. Once a component's prefix is in place, the others
of the same component and platform that nothing asked for in `UNUSED_DAYS` go, and with them the
sources no prefix left was built from.
"""

import hashlib
import os
import re
import shutil
import stat
import subprocess
import time
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from tools.check import process
from tools.checkout import REPO

SOURCE = REPO / "cmake" / "thirdparty"
PINS = REPO / "cmake" / "ThirdParty.cmake"
TOOLCHAINS = REPO / "cmake" / "toolchains"
# Under HOME, so a build container whose HOME is elsewhere can mount the host's root there.
ROOT_IN_HOME = Path(".local", "share", "opensu-thirdparty")
DEFAULT_ROOT = Path.home() / ROOT_IN_HOME
# Pinned sources fetched once for every prefix under a root (cmake/thirdparty/PinnedSource.cmake).
SOURCES = "sources"
# Written last, so its presence says the prefix is whole; touched by each use.
COMPLETE = "complete.txt"
# How long a superseded prefix is kept for the trees that may still be on its revision.
UNUSED_DAYS = 2.0
# What starts the name of one being removed.
DROPPING = ".dropping-"
# The build image a Linux step runs in names itself here (tools/check/container.py, the AppImage's).
IMAGE_VARIABLE = "OPENSU_BUILD_IMAGE"


@dataclass(frozen=True)
class Toolchain:
    """What a prefix is built with: the platform, the CMake arguments naming the compilers or
    toolchain file, the compilers whose versions it depends on, the build image it is built in
    (empty where there is none) and the components a tree built without them leaves out."""

    platform: str
    arguments: Sequence[str]
    compilers: Sequence[str] = ()
    image: str = ""
    omitted: frozenset[str] = frozenset()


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


@dataclass(frozen=True)
class Component:
    """One cmake/thirdparty file (`name`.cmake), the pins it builds (`OPENSU_<pin>_*` in
    cmake/ThirdParty.cmake), the platform families it is built for and whether cargo builds it."""

    name: str
    pins: tuple[str, ...]
    families: tuple[str, ...]
    rust: bool = False


EVERYWHERE = ("linux", "android", "windows", "macos")
COMPONENTS = (
    Component("PyroWave", ("PYROWAVE", "GRANITE"), EVERYWHERE),
    Component("Opus", ("OPUS",), ("android",)),
    Component("Gamescope", ("GAMESCOPE",), ("linux",)),
    # The Gamescope fork's private Wayland protocols, as XML.
    Component("GamescopeProtocols", ("GAMESCOPE",), ("linux",)),
    Component("DBusProxy", ("DBUS_PROXY",), ("linux",)),
    Component("SDL", ("SDL", "SDL_TTF", "SDL_IMAGE"), ("linux",)),
    # Gamescope's frame generation library, from the Gamescope fork's source.
    Component("FrameGen", ("GAMESCOPE",), ("linux", "android")),
    Component("Librashader", ("LIBRASHADER",), EVERYWHERE, rust=True),
    Component("Libzt", ("LIBZT",), EVERYWHERE),
)


def components(toolchain: Toolchain) -> list[Component]:
    """The components `toolchain`'s platform builds, in build order, less those it omits."""
    family = toolchain.platform.split("-", 1)[0]
    return [
        component
        for component in COMPONENTS
        if family in component.families and component.name not in toolchain.omitted
    ]


def _pin_lines(pins: Sequence[str]) -> list[str]:
    """The lines of cmake/ThirdParty.cmake that set `pins`; a pin it lacks is refused."""
    text = PINS.read_text()
    lines = []
    for pin in pins:
        found = re.findall(rf"^set\(OPENSU_{pin}_(?:REPOSITORY|COMMIT) .*$", text, re.MULTILINE)
        if len(found) != 2:
            raise RuntimeError(f"{PINS} does not pin {pin} (its repository and commit)")
        lines += found
    return lines


def identity(component: Component, toolchain: Toolchain, env: Mapping[str, str]) -> str:
    """Everything `component`'s prefix depends on, one item per line."""
    # Paths into the checkout are named relative to it, so every checkout shares one prefix.
    arguments = [arg.replace(str(REPO), "<checkout>") for arg in toolchain.arguments]
    lines = [
        f"platform {toolchain.platform}",
        f"component {component.name}",
        *(f"argument {arg}" for arg in arguments),
    ]
    if toolchain.image:
        lines.append(f"image {toolchain.image}")
    lines += (f"pin {line}" for line in _pin_lines(component.pins))
    own = [
        SOURCE / f"{component.name}.cmake",
        SOURCE / "CMakeLists.txt",
        SOURCE / "PinnedSource.cmake",
    ]
    files = [*own, *(p for p in TOOLCHAINS.rglob("*") if p.is_file())]
    for path in sorted(files):
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        lines.append(f"file {path.relative_to(REPO).as_posix()} {digest}")
    for compiler in toolchain.compilers:
        lines.append(f"compiler {compiler}: {_version([compiler, '--version'], env).strip()}")
    if component.rust:
        lines.append(f"rustc: {_version(['rustc', '-vV'], env).strip()}")
    return "\n".join(lines) + "\n"


def prefix(
    component: Component, toolchain: Toolchain, env: Mapping[str, str], root: Path = DEFAULT_ROOT
) -> Path:
    """`component`'s prefix for `toolchain`, whether or not it is built yet."""
    digest = hashlib.sha256(identity(component, toolchain, env).encode()).hexdigest()[:16]
    return root / f"{toolchain.platform}-{component.name.lower()}-{digest}"


def prefixes(toolchain: Toolchain, env: Mapping[str, str], root: Path = DEFAULT_ROOT) -> list[Path]:
    """Every prefix `toolchain` builds, whether or not they are built yet."""
    return [prefix(component, toolchain, env, root) for component in components(toolchain)]


def search_path(paths: Sequence[Path]) -> str:
    """`paths` as one CMAKE_PREFIX_PATH value."""
    return ";".join(str(path) for path in paths)


def require(toolchain: Toolchain, env: Mapping[str, str], root: Path = DEFAULT_ROOT) -> list[Path]:
    """The built prefixes; refused when `deps` has not built one."""
    paths = prefixes(toolchain, env, root)
    for path in paths:
        if not (path / COMPLETE).is_file():
            raise RuntimeError(f"no third-party prefix at {path}; `tools.check deps` builds it")
        (path / COMPLETE).touch()
    return paths


def ensure(
    toolchain: Toolchain, env: Mapping[str, str], jobs: int, root: Path = DEFAULT_ROOT
) -> list[Path]:
    """The prefixes for `toolchain`, each built first when it is missing, with `jobs` compilers
    at once (the Gamescope fork's ninja included)."""
    paths = [_ensure(component, toolchain, env, jobs, root) for component in components(toolchain)]
    drop_unused(root, paths)
    return paths


def _idle_days(path: Path) -> float:
    return (time.time() - path.stat().st_mtime) / 86400


def drop_unused(root: Path, current: Sequence[Path], days: float = UNUSED_DAYS) -> list[Path]:
    """Removes the prefixes of `current`'s components and platforms that are not in it and were not
    asked for in `days`, then every source older than that which no prefix left names; what went."""
    families = {path.name.rpartition("-")[0] for path in current}
    dropped = []
    for path in sorted(root.iterdir()):
        if path.name.startswith(DROPPING):
            # Left by a removal that was stopped.
            if time.time() - path.stat().st_ctime >= days * 86400:
                _remove(path)
            continue
        name, _, _ = path.name.rpartition("-")
        if path in current or name not in families:
            continue
        # One without the mark is a build that broke off, or one that still runs.
        mark = path / COMPLETE
        if _idle_days(mark if mark.is_file() else path) >= days:
            dropped.append(path)
    left = {path for path in root.iterdir() if (path / COMPLETE).is_file()} - set(dropped)
    named = "\n".join((path / COMPLETE).read_text() for path in left)
    sources = root / SOURCES
    for path in sorted(sources.iterdir()) if sources.is_dir() else []:
        commit = path.name.rpartition("-")[2].split(".")[0]
        if path.is_dir() and commit not in named and _idle_days(path) >= days:
            dropped.append(path)
    return [path for path in dropped if _drop(root, path)]


def _drop(root: Path, path: Path) -> bool:
    """Removes `path`, moved aside first so that of two builds at it only one does; whether this
    one did."""
    aside = root / f"{DROPPING}{os.getpid()}-{path.name}"
    try:
        path.rename(aside)
    except FileNotFoundError:
        return False
    print(f"+ removing unused {path}", flush=True)
    _remove(aside)
    return True


def _ensure(
    component: Component,
    toolchain: Toolchain,
    env: Mapping[str, str],
    jobs: int,
    root: Path,
) -> Path:
    path = prefix(component, toolchain, env, root)
    if (path / COMPLETE).is_file():
        (path / COMPLETE).touch()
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
            f"-DOPENSU_THIRDPARTY_COMPONENT={component.name}",
            f"-DOPENSU_GAMESCOPE_JOBS={jobs}", f"-DOPENSU_SOURCE_CACHE={root / SOURCES}",
            *toolchain.arguments,
        ],
        build_env,
    )  # fmt: skip
    process.run(["cmake", "--build", build_dir, "--parallel", str(jobs)], build_env)
    process.run(["cmake", "--install", build_dir], build_env)
    (stage / COMPLETE).write_text(identity(component, toolchain, env))
    try:
        stage.rename(path)
    except OSError:
        # Another build of the same prefix finished first; its copy is the same.
        if not (path / COMPLETE).is_file():
            raise
    _remove(work)
    print(f"+ third-party prefix {path}", flush=True)
    return path
