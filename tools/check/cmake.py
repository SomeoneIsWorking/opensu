"""Configuring, building, testing and installing openSU with CMake and Clang."""

import dataclasses
import json
import os
import platform
import re
import shutil
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field
from pathlib import Path

from tools.check import deps, macos, process, thirdparty, windows
from tools.check.deps import Deps
from tools.checkout import REPO

GAMESCOPE_MODES = ("on", "off")
PYROWAVE_MODES = ("on", "off")
PLATFORMS = ("linux", "windows", "macos")
# lines: line tables only, zstd-compressed, for backtraces and profiles; full: CMake's own -g.
DEBUG_INFO = ("lines", "full")
LINE_TABLES_FLAGS = "-O2 -DNDEBUG -gline-tables-only -gz=zstd"
LLD_INSTALL = (
    "the build image (packaging/ci) installs it; by hand: Fedora `sudo dnf install lld`, Debian "
    "and Ubuntu `sudo apt install lld`, Arch `sudo pacman -S lld`"
)
# The caller's limit on compilers, else one for every core.
JOBS_VARIABLE = "CMAKE_BUILD_PARALLEL_LEVEL"
DEFAULT_JOBS = int(os.environ.get(JOBS_VARIABLE) or os.cpu_count() or 1)
# In a configured tree: the command that configured it.
CONFIGURED_WITH = "opensu-configured-with.json"


@dataclass(frozen=True)
class Plan:
    """One build tree: where it lives, the OS it builds for, what it builds against, whether it
    stages the Gamescope fork and with which extra meson options the prefix builds it (Linux only),
    whether it builds PyroWave (off: neither it nor Granite is built, and remote play codes video
    with the hardware codecs alone),
    how many compilers or clang-tidy processes run at once, and, on Linux, how much debug info a
    RelWithDebInfo build keeps and whether it links with lld."""

    build_dir: Path
    deps: Deps
    platform: str = "linux"
    gamescope: str = "on"
    gamescope_meson_options: str = ""
    pyrowave: str = "on"
    build_type: str = "RelWithDebInfo"
    install_prefix: str = "/usr/local"
    defines: Sequence[str] = field(default_factory=tuple)
    jobs: int = DEFAULT_JOBS
    debug_info: str = "full"
    lld: bool = False

    @property
    def cmake_dir(self) -> Path:
        return self.build_dir / "cmake"

    @property
    def scratch(self) -> Path:
        return self.build_dir / "tmp"

    def toolchain(self, env: Mapping[str, str]) -> thirdparty.Toolchain:
        """The compilers the shared third-party prefixes this tree uses are built with, and the
        components it leaves out."""
        if self.pyrowave not in PYROWAVE_MODES:
            raise ValueError(f"pyrowave must be one of {PYROWAVE_MODES}, not {self.pyrowave}")
        omitted = frozenset() if self.pyrowave == "on" else frozenset({"PyroWave"})
        return dataclasses.replace(self._compilers(env), omitted=omitted)

    def _compilers(self, env: Mapping[str, str]) -> thirdparty.Toolchain:
        if self.platform == "windows":
            return thirdparty.Toolchain(
                "windows-x64", [f"-DCMAKE_TOOLCHAIN_FILE={windows.TOOLCHAIN}"], ["clang-cl"]
            )
        if self.platform == "macos":
            defines = macos.compiler_defines(env)
            compilers = [d.split("=", 1)[1] for d in defines if "_COMPILER=" in d]
            return thirdparty.Toolchain("macos-arm64", defines, compilers)
        image = env.get(thirdparty.IMAGE_VARIABLE, "")
        if not image:
            raise RuntimeError(
                f"Linux steps run in a build image, which names itself in "
                f"{thirdparty.IMAGE_VARIABLE}; run them through tools.check or tools.package"
            )
        arguments = ["-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++"]
        if self.gamescope_meson_options:
            arguments.append(f"-DOPENSU_GAMESCOPE_MESON_OPTIONS={self.gamescope_meson_options}")
        return thirdparty.Toolchain(
            f"linux-{platform.machine()}", arguments, ["clang", "clang++"], image
        )

    def configure_args(self, env: Mapping[str, str]) -> list[str]:
        if self.platform not in PLATFORMS:
            raise ValueError(f"platform must be one of {PLATFORMS}, not {self.platform}")
        if self.gamescope not in GAMESCOPE_MODES:
            raise ValueError(f"gamescope must be one of {GAMESCOPE_MODES}, not {self.gamescope}")
        prefixes = thirdparty.require(self.toolchain(env), env)
        found = f"-DCMAKE_PREFIX_PATH={thirdparty.search_path(prefixes)}"
        if self.platform == "windows":
            return [
                "cmake", "-S", str(REPO), "-B", str(self.cmake_dir), "-G", "Ninja",
                f"-DCMAKE_BUILD_TYPE={self.build_type}",
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                f"-DLUCENT_ROOT={self.deps.lucent}",
                f"-DGPU2D_ROOT={self.deps.gpu2d}",
                found,
                *windows.configure_defines(self.deps.vcpkg, self.build_dir),
                self.pyrowave_define,
                *self.defines,
            ]  # fmt: skip
        if self.platform == "macos":
            return [
                "cmake", "-S", str(REPO), "-B", str(self.cmake_dir), "-G", "Ninja",
                f"-DCMAKE_BUILD_TYPE={self.build_type}",
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                f"-DLUCENT_ROOT={self.deps.lucent}",
                f"-DGPU2D_ROOT={self.deps.gpu2d}",
                found,
                *macos.configure_defines(self.deps.vcpkg, self.build_dir, env),
                self.pyrowave_define,
                *self.defines,
            ]  # fmt: skip
        args = [
            "cmake",
            "-S",
            str(REPO),
            "-B",
            str(self.cmake_dir),
            "-G",
            "Ninja",
            "-DCMAKE_C_COMPILER=clang",
            "-DCMAKE_CXX_COMPILER=clang++",
            f"-DCMAKE_BUILD_TYPE={self.build_type}",
            f"-DCMAKE_INSTALL_PREFIX={self.install_prefix}",
            "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
            f"-DLUCENT_ROOT={self.deps.lucent}",
            f"-DGPU2D_ROOT={self.deps.gpu2d}",
            found,
        ]
        args.append(f"-DOPENSU_BUILD_GAMESCOPE={'ON' if self.gamescope == 'on' else 'OFF'}")
        args.append(self.pyrowave_define)
        args += self.linux_footprint_args(env)
        args += list(self.defines)
        return args

    @property
    def pyrowave_define(self) -> str:
        return f"-DOPENSU_BUILD_PYROWAVE={'ON' if self.pyrowave == 'on' else 'OFF'}"

    def linux_footprint_args(self, env: Mapping[str, str]) -> list[str]:
        """The debug info and linker defines of a Linux tree; lld is refused when missing rather
        than replaced, so a tree's link never changes with the machine."""
        if self.debug_info not in DEBUG_INFO:
            raise ValueError(f"debug_info must be one of {DEBUG_INFO}, not {self.debug_info}")
        args = []
        if self.debug_info == "lines":
            args += [
                f"-DCMAKE_C_FLAGS_RELWITHDEBINFO={LINE_TABLES_FLAGS}",
                f"-DCMAKE_CXX_FLAGS_RELWITHDEBINFO={LINE_TABLES_FLAGS}",
                *(f"-DCMAKE_{kind}_LINKER_FLAGS_RELWITHDEBINFO=-gz=zstd"
                  for kind in ("EXE", "SHARED", "MODULE")),
            ]  # fmt: skip
        if self.lld:
            if shutil.which("ld.lld", path=env.get("PATH")) is None:
                raise SystemExit(f"openSU links with lld, and ld.lld is not on PATH; {LLD_INSTALL}")
            args.append("-DCMAKE_LINKER_TYPE=LLD")
        return args


def compiler_id(cmake_dir: Path, language: str = "CXX") -> str:
    """CMAKE_<language>_COMPILER_ID of a configured tree."""
    for path in (cmake_dir / "CMakeFiles").glob(f"*/CMake{language}Compiler.cmake"):
        pattern = rf'set\(CMAKE_{language}_COMPILER_ID "([^"]*)"\)'
        match = re.search(pattern, path.read_text())
        if match:
            return match.group(1)
    return ""


def missing_tools(cmake_dir: Path) -> list[str]:
    """The toolchain file and compilers a configured tree recorded that are no longer there, as a
    moved toolchain leaves them."""
    recorded = {
        "*/CMakeSystem.cmake": r'^include\("([^"]+)"\)',
        "*/CMake*Compiler.cmake": r'^set\(CMAKE_[A-Z]+_COMPILER "([^"]+)"\)',
    }
    missing = []
    for files, pattern in recorded.items():
        for path in (cmake_dir / "CMakeFiles").glob(files):
            match = re.search(pattern, path.read_text(), re.MULTILINE)
            if match and not Path(match.group(1)).is_file():
                missing.append(f"{match.group(1)} is gone")
    return missing


# What a tree's compilers and packages are found in; a cache that names other ones keeps paths into
# them.
DEPENDENCY_ROOTS = (
    "CMAKE_PREFIX_PATH",
    "CMAKE_FIND_ROOT_PATH",
    "CMAKE_TOOLCHAIN_FILE",
    "VCPKG_TARGET_TRIPLET",
)


def moved_roots(cmake_dir: Path, args: Sequence[str]) -> list[str]:
    """The dependency roots `args` set to other values than a configured tree's cache holds."""
    cache = cmake_dir / "CMakeCache.txt"
    if not cache.is_file():
        return []
    text = cache.read_text()
    moved = []
    for name in DEPENDENCY_ROOTS:
        wanted = next((a.split("=", 1)[1] for a in args if a.startswith(f"-D{name}=")), None)
        held = re.search(rf"^{name}:[A-Z]+=(.*)$", text, re.MULTILINE)
        if wanted is not None and held is not None and held.group(1) != wanted:
            moved.append(f"{name} {held.group(1)} -> {wanted}")
    return moved


def configured_source(cmake_dir: Path) -> Path | None:
    """The source directory a configured tree was generated from, None before configure."""
    cache = cmake_dir / "CMakeCache.txt"
    if not cache.is_file():
        return None
    match = re.search(r"^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$", cache.read_text(), re.MULTILINE)
    return Path(match.group(1)).resolve() if match else None


def require_own_tree(cmake_dir: Path) -> None:
    """Refuse a tree configured from another checkout, whose build, lint and tests are not this
    checkout's."""
    source = configured_source(cmake_dir)
    # A container may show one checkout at two paths, neither a link (/home and /var/home).
    if source is not None and not (source.is_dir() and source.samefile(REPO)):
        raise RuntimeError(f"{cmake_dir} is configured from {source}, not from {REPO}")


def prepare(plan: Plan, env: Mapping[str, str]) -> None:
    """The pinned sources, then the shared third-party prefixes built with the tree's compilers."""
    deps.fetch(plan.deps, env, plan.platform)
    thirdparty.ensure(plan.toolchain(env), env, plan.jobs)


def configure(plan: Plan, env: Mapping[str, str]) -> None:
    """The tree configured from scratch or again, against the pinned sources, which it puts in
    place first."""
    prepare(plan, env)
    languages = ("C", "CXX") if plan.platform == "linux" else ("CXX",)
    # Xcode's Clang reports itself as AppleClang.
    expected = "AppleClang" if plan.platform == "macos" else "Clang"
    args = plan.configure_args(env)
    stamp = plan.cmake_dir / CONFIGURED_WITH
    stamp.unlink(missing_ok=True)
    wanted = json.dumps(args)
    # CMake drops the -D arguments when it resets a cache whose compiler changed.
    fresh = any(compiler_id(plan.cmake_dir, lang) not in ("", expected) for lang in languages)
    if moved := moved_roots(plan.cmake_dir, args) + missing_tools(plan.cmake_dir):
        print(f"+ starting {plan.cmake_dir}'s cache afresh: {'; '.join(moved)}", flush=True)
        fresh = True
    if fresh:
        args.append("--fresh")
    process.run(args, env)
    for language in languages:
        found = compiler_id(plan.cmake_dir, language)
        if found != expected:
            raise RuntimeError(
                f"{plan.cmake_dir} is configured with {found or 'no'} {language} compiler, "
                f"not {expected}"
            )
    stamp.write_text(wanted)


def ensure_configured(plan: Plan, env: Mapping[str, str]) -> None:
    """The pinned sources in place and the tree configured with this plan's command; a tree that
    already is stays as it is."""
    prepare(plan, env)
    stamp = plan.cmake_dir / CONFIGURED_WITH
    current = stamp.is_file() and stamp.read_text() == json.dumps(plan.configure_args(env))
    if not current or missing_tools(plan.cmake_dir):
        configure(plan, env)


def require_configured(plan: Plan, env: Mapping[str, str], prefixes: bool = True) -> None:
    """Refuse a step that reads a built tree before `build` has made it,
    while it is configured against a prefix other than the one the pins name now (unless
    `prefixes` is false), or while a pinned source is checked out at another commit."""
    cache = plan.cmake_dir / "CMakeCache.txt"
    if not cache.is_file():
        raise RuntimeError(
            f"{plan.cmake_dir} is not configured: run the build step first "
            "(or `all`, which runs every step)"
        )
    match = re.search(r"^CMAKE_PREFIX_PATH:[A-Z]+=(.*)$", cache.read_text(), re.MULTILINE)
    configured = match.group(1) if match else None
    wanted = (
        thirdparty.search_path(thirdparty.prefixes(plan.toolchain(env), env))
        if prefixes
        else configured
    )
    if configured != wanted:
        raise RuntimeError(
            f"{plan.cmake_dir} is configured against third-party prefixes {configured or 'none'}, "
            f"and the pins now name {wanted}: run the build step"
        )
    if moved := deps.stale(plan.deps, env):
        raise RuntimeError(f"{'; '.join(moved)}: run the build step")


def build(plan: Plan, env: Mapping[str, str], targets: Sequence[str] = ()) -> None:
    """Everything, or `targets` alone."""
    ensure_configured(plan, env)
    if (plan.cmake_dir / ".ninja_deps").exists():
        # Ninja keeps a damaged record in its log and then rebuilds what follows it every time.
        process.run(["ninja", "-C", plan.cmake_dir, "-t", "recompact"], env)
    wanted = ["--target", *targets] if targets else []
    # cargo, which builds librashader under one ninja job, would otherwise start a job per core.
    process.run(
        ["cmake", "--build", plan.cmake_dir, "--parallel", str(plan.jobs), *wanted],
        {**env, "CARGO_BUILD_JOBS": str(plan.jobs)},
    )


def test(plan: Plan, env: Mapping[str, str]) -> None:
    # On Linux the tests run on the host, outside the build image whose compilers name the
    # prefixes: the build step, in the image, has just checked them.
    require_configured(plan, env, prefixes=plan.platform != "linux")
    if plan.platform == "windows":
        env = windows.lavapipe(plan.build_dir / "lavapipe", env)
    if plan.platform == "macos":
        env = macos.with_moltenvk(plan.build_dir / "moltenvk", env)
    ctest = ["ctest", "--test-dir", plan.cmake_dir, "--output-on-failure"]
    process.run([*ctest, "--parallel", str(plan.jobs)], env)


def install_to(plan: Plan, prefix: Path, component: str, env: Mapping[str, str]) -> None:
    """Install one component into `prefix` as it is, for a package that is its own prefix."""
    require_configured(plan, env)
    process.run(
        ["cmake", "--install", plan.cmake_dir, "--component", component, "--prefix", prefix], env
    )


def install(plan: Plan, destdir: Path, component: str, env: Mapping[str, str]) -> None:
    """Install one component under `destdir`, stripped."""
    require_configured(plan, env)
    process.run(
        ["cmake", "--install", plan.cmake_dir, "--component", component, "--strip"],
        {**env, "DESTDIR": str(destdir)},
    )
