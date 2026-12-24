"""The Gradle project staged under build/android/project: the sources in packaging/android, SDL's
and android-port's Java, the assets and every ABI's libraries."""

import shutil
from pathlib import Path
from types import ModuleType

from tools.checkout import REPO
from tools.package.android import config


def stage(layout: config.Layout, port: ModuleType, prefix: Path) -> Path:
    project = layout.project
    if project.exists():
        shutil.rmtree(project)
    shutil.copytree(config.SOURCE / "app", project / "app")
    for name in ("build.gradle", "gradle.properties", "settings.gradle"):
        shutil.copy2(config.SOURCE / name, project / name)
    wrapper = project / "gradle" / "wrapper"
    wrapper.mkdir(parents=True)
    shutil.copy2(config.SOURCE / "gradle-wrapper.properties", wrapper)
    port.stage_gradle_runtime(prefix, project)
    # The Activity copies these to filesDir/share/opensu, where the shell reads them as files.
    shutil.copytree(REPO / "assets", project / "app/src/main/assets/opensu")
    return project


def stage_libraries(
    layout: config.Layout, port: ModuleType, profile: object, abi: str, *, with_symbols: bool
) -> None:
    """libmain.so, SDL3 and libc++ through android-port; then the runner, librashader and PyroWave
    beside them, where `installLayout` and the loader look; all without debug information.
    `with_symbols` leaves libmain.so's, from which Gradle makes the symbols Google Play reads
    crashes with."""
    port.stage_package_runtime(profile)
    if with_symbols:
        shutil.copy2(layout.native_library(abi), profile.jni_libs / abi)
    built = layout.native_dir(abi)
    for library in (
        built / "src" / "libopensu-retro.so",
        built / "lib" / "opensu" / "librashader.so",
        built / "lib" / "opensu" / "libpyrowave-shared.so",
    ):
        if not library.is_file():
            raise config.refuse(f"the {abi} build has no {library.name}")
        port.stage_stripped_library(library, profile.jni_libs / abi / library.name, layout.ndk)
