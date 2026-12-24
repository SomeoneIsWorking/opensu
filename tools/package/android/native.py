"""The shared native prefix and openSU's libraries per ABI: libmain.so,
libopensu-retro.so and librashader.so."""

from collections.abc import Mapping
from pathlib import Path
from types import ModuleType

from tools.check import process, thirdparty
from tools.check.cmake import DEFAULT_JOBS, missing_tools, moved_roots, require_own_tree
from tools.check.deps import Deps
from tools.checkout import REPO
from tools.package.android import config

TARGETS = ("opensu", "opensu-retro", "opensu_librashader")


def ensure_prefix(layout: config.Layout, port: ModuleType, abi: str) -> object:
    """The shared prefix for `abi`, built once when it is missing or lacks a capability; returns
    the profile that names it."""
    profile = port.load_android_port_profile(layout.write_profile(abi))
    try:
        port.validate_native_dependency_prefix(profile)
    except SystemExit as missing:
        print(f"building the {abi} prefix: {missing}", flush=True)
        port.build_native_dependencies(
            port.native_dependency_request_for_profile(profile, layout.ndk), DEFAULT_JOBS
        )
        port.validate_native_dependency_prefix(profile)
    return profile


def build(
    layout: config.Layout,
    port: ModuleType,
    prefix: Path,
    sources: Deps,
    abi: str,
    env: Mapping[str, str],
) -> Path:
    """Configure and build the libraries for `abi` against the shared `prefix`; returns the build
    directory."""
    build_dir = layout.native_dir(abi)
    require_own_tree(build_dir)
    # Installed away from their build trees, so with the NDK's own toolchain file: android-port's
    # static libraries name their objects instead of holding them.
    installed = [
        f"-DCMAKE_TOOLCHAIN_FILE={layout.ndk / 'build' / 'cmake' / 'android.toolchain.cmake'}",
        f"-DANDROID_ABI={abi}",
        f"-DANDROID_PLATFORM=android-{config.API_LEVEL}",
        "-DANDROID_STL=c++_shared",
    ]
    shared = thirdparty.ensure(thirdparty.Toolchain(f"android-{abi}", installed), env, DEFAULT_JOBS)
    native_env = {
        **env,
        # Only the prefix's packages, linked statically with what they need.
        "PKG_CONFIG_LIBDIR": str(prefix / "lib" / "pkgconfig"),
        "PKG_CONFIG_PATH": "",
    }
    args = [
        "cmake",
        "-S",
        str(REPO),
        "-B",
        str(build_dir),
        "-G",
        "Ninja",
        *port.toolchain_arguments(layout.ndk, abi, config.API_LEVEL),
        "-DCMAKE_BUILD_TYPE=Release",
        # The NDK's toolchain finds packages under these roots only.
        f"-DCMAKE_FIND_ROOT_PATH={prefix};{thirdparty.search_path(shared)}",
        "-DPKG_CONFIG_ARGN=--static",
        # openSU's std::jthread and std::stop_token are experimental in the NDK's libc++.
        "-DCMAKE_CXX_FLAGS=-fexperimental-library",
        f"-DLUCENT_ROOT={sources.lucent}",
        f"-DGPU2D_ROOT={sources.gpu2d}",
        "-DOPENSU_BUILD_GAMESCOPE=OFF",
        "-DOPENSU_BUILD_LIBRASHADER=ON",
        # The NDK's own shader compiler, so the host needs none.
        f"-DGLSLC={layout.ndk / 'shader-tools' / 'linux-x86_64' / 'glslc'}",
    ]
    if moved := moved_roots(build_dir, args) + missing_tools(build_dir):
        print(f"+ starting {build_dir}'s cache afresh: {'; '.join(moved)}", flush=True)
        args.append("--fresh")
    process.run(args, native_env)
    process.run(["cmake", "--build", build_dir, "--target", *TARGETS], native_env)
    return build_dir
