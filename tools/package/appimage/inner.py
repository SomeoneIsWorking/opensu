"""The AppImage build inside the build container: compile, test, install, bundle, pack."""

import shutil
from pathlib import Path

from tools.check import cmake, deps, process
from tools.package import fumarole, plugins
from tools.package.appimage import appdir, bundle, config, pack, plugin

# Everything openSU installs; session mode is staged by openSU itself, naming the
# AppImage file.
INSTALL_COMPONENT = "Unspecified"
SIGNIN_XPI = "opensu-signin.xpi"


def plan_for(layout: config.Layout, version: str) -> cmake.Plan:
    return cmake.Plan(
        build_dir=layout.root,
        deps=deps.Deps(layout.deps),
        gamescope="on",
        gamescope_meson_options=config.GAMESCOPE_MESON_OPTIONS,
        build_type="Release",
        install_prefix="/usr",
        defines=(
            "-DOPENSU_DESKTOP_EXEC=opensu",
            f"-DOPENSU_VERSION={version}",
            # The host's libavcodec is another library version on each distribution.
            "-DOPENSU_BUILD_VAAPI=OFF",
        ),
    )


def pack_plugins(layout: config.Layout, version: str) -> list[Path]:
    """The plugins alone, built and packed for the plugins' repository."""
    env = process.build_environment(layout.scratch)
    plan = plan_for(layout, version)
    cmake.configure(plan, env)
    cmake.build(plan, env, tuple(plugins.PLUGINS))
    return plugins.pack(
        plan.cmake_dir, layout.scratch, layout.out, plugin.SYSTEM, plugin.finish, env
    )


def build(layout: config.Layout, version: str) -> Path:
    env = process.build_environment(layout.scratch)
    plan = plan_for(layout, version)
    cmake.configure(plan, env)
    # The tests need a systemd user manager; CI runs them in tools.check's container.
    cmake.build(plan, env)
    if layout.appdir.exists():
        shutil.rmtree(layout.appdir)
    cmake.install(plan, layout.appdir, INSTALL_COMPONENT, env)
    bundled = bundle.bundle(layout.appdir / "usr", config.GLIBC_FLOOR, env)
    print(f"bundled {len(bundled)} libraries: {' '.join(bundled)}", flush=True)
    # After the bundle step, which would point its libraries at openSU's: it carries its own.
    fumarole.place(layout.appdir / "usr" / "libexec" / "opensu", layout.downloads, fumarole.LINUX)
    appdir.finish(layout.appdir)
    appimage = pack.pack(layout, version, env)
    plugins.pack(plan.cmake_dir, layout.scratch, layout.out, plugin.SYSTEM, plugin.finish, env)
    # The browser loads the sign-in extension, so the release carries it beside the AppImage.
    shutil.copy2(layout.appdir / "usr" / "share" / "opensu" / SIGNIN_XPI, layout.out / SIGNIN_XPI)
    return appimage
