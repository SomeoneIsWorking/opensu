"""The AppImage build inside the build container: compile, test, install, bundle, pack."""

import shutil
from pathlib import Path

from tools.check import cmake, deps, process
from tools.package.appimage import appdir, bundle, config, pack

# Everything Painted Wall installs; session mode is staged by Painted Wall itself, naming the
# AppImage file.
INSTALL_COMPONENT = "Unspecified"
SIGNIN_XPI = "paintedwall-signin.xpi"


def plan_for(layout: config.Layout, version: str) -> cmake.Plan:
    return cmake.Plan(
        build_dir=layout.root,
        deps=deps.Deps(layout.deps),
        gamescope="on",
        gamescope_meson_options=config.GAMESCOPE_MESON_OPTIONS,
        build_type="Release",
        install_prefix="/usr",
        defines=(
            "-DPAINTEDWALL_DESKTOP_EXEC=paintedwall",
            f"-DPAINTEDWALL_VERSION={version}",
            # The host's libavcodec is another library version on each distribution.
            "-DPAINTEDWALL_BUILD_VAAPI=OFF",
            # The SDL fork only lets the hardware decoder's pictures reach the GPU unread.
            "-DPAINTEDWALL_BUILD_SDL_FORK=OFF",
        ),
    )


def build(layout: config.Layout, version: str) -> Path:
    env = process.build_environment(layout.scratch)
    plan = plan_for(layout, version)
    cmake.prepare(plan, env)
    cmake.configure(plan, env)
    # The tests need a systemd user manager; CI runs them in tools.check's container.
    cmake.build(plan, env)
    if layout.appdir.exists():
        shutil.rmtree(layout.appdir)
    cmake.install(plan, layout.appdir, INSTALL_COMPONENT, env)
    bundled = bundle.bundle(layout.appdir / "usr", config.GLIBC_FLOOR, env)
    print(f"bundled {len(bundled)} libraries: {' '.join(bundled)}", flush=True)
    appdir.finish(layout.appdir)
    appimage = pack.pack(layout, version, env)
    # The browser loads the sign-in extension, so the release carries it beside the AppImage.
    shutil.copy2(
        layout.appdir / "usr" / "share" / "paintedwall" / SIGNIN_XPI, layout.out / SIGNIN_XPI
    )
    return appimage
