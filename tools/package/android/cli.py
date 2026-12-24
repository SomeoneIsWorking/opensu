"""`uv run --frozen python -m tools.package.android build [--store S] [--build-dir D]`.

Builds openSU for arm64-v8a, armeabi-v7a and x86_64 against the shared android-port prefix
(built once when missing), stages the Gradle project, assembles and signs the release APK
with the key in OPENSU_ANDROID_KEYSTORE (base64) or OPENSU_ANDROID_KEYSTORE_FILE, with
OPENSU_ANDROID_KEYSTORE_PASSWORD, OPENSU_ANDROID_KEY_ALIAS and
OPENSU_ANDROID_KEY_PASSWORD, checks it and writes D/out/OpenSU-<version>-android.apk and
its .sha256 (D: build/android), with the libraries that name a crash's lines beside it
(-symbols.zip, symbols.py). `--debuggable` makes the same release-signed APK debuggable
(OpenSU-<version>-android-debuggable.apk), so it installs over a player's without wiping its
data and `run-as` reads its log; it is never published. `--abi NAME` makes that one for a single
kind of processor, for trying a change on one device.

`--store play` builds Google Play's app bundle instead (D/out/OpenSU-<version>-play.aab). Play
installs and updates it and allows no fetched code, so it has no updater of its own, no libretro
runner and no core or emulator downloads (packaging/android/app/src/play). The same variables name
Play's upload key then; Google signs what players get with a key of its own.
"""

import argparse
import hashlib
import shutil
from dataclasses import dataclass
from pathlib import Path

from tools.check import deps, process
from tools.package import DISPLAY_NAME, FILE_STEM
from tools.package.android import (
    apk,
    bundle,
    config,
    native,
    port,
    project,
    signing,
    symbols,
    version,
    windows_games,
)


@dataclass(frozen=True)
class Store:
    """One product flavor of packaging/android/app/build.gradle as this tool builds it."""

    task: str
    built: str
    suffix: str


STORES = {
    "direct": Store(
        ":app:assembleDirectRelease", "apk/direct/release/app-direct-release.apk", "android.apk"
    ),
    "play": Store(":app:bundlePlayRelease", "bundle/playRelease/app-play-release.aab", "play.aab"),
}


def build(store_name: str, debuggable: bool, build_dir: Path, abis: tuple[str, ...]) -> int:
    store = STORES[store_name]
    layout = config.layout_from_environment(build_dir)
    env = process.build_environment(layout.scratch)
    sources = deps.Deps(layout.sources)
    deps.fetch(sources, env)
    android_port = port.load(layout.android_port, env)
    profiles = {abi: native.ensure_prefix(layout, android_port, abi) for abi in abis}
    for abi in abis:
        native.build(layout, android_port, profiles[abi].prefix, sources, abi, env)
    gradle_project = project.stage(layout, android_port, profiles[abis[0]].prefix)
    if store_name == "direct":
        windows_games.stage(layout, gradle_project)
    for abi, profile in profiles.items():
        project.stage_libraries(
            layout, android_port, profile, abi, with_symbols=store_name == "play"
        )
    name = version.describe()
    java = android_port.select_java_home(minimum=17, maximum=26)
    # Gradle refuses two SDK variables that spell the same SDK differently.
    gradle_env = {
        **{name: value for name, value in env.items() if name != "ANDROID_SDK_ROOT"},
        **signing.gradle_environment(env, layout.scratch),
        "ANDROID_HOME": str(layout.sdk),
        "JAVA_HOME": str(java),
        "OPENSU_ANDROID_DISPLAY_NAME": DISPLAY_NAME,
        "OPENSU_ANDROID_VERSION_NAME": name,
        "OPENSU_ANDROID_VERSION_CODE": str(version.code(name)),
        "OPENSU_ANDROID_DEBUGGABLE": "1" if debuggable else "0",
    }
    process.run(
        ["./gradlew", "--no-daemon", "--console=plain", "--stacktrace", store.task],
        gradle_env,
        cwd=gradle_project,
    )
    built = gradle_project / "app/build/outputs" / store.built
    if store_name == "play":
        signer = bundle.inspect(built, java)
    else:
        signer = apk.inspect(built, layout, android_port, abis)
    layout.out.mkdir(parents=True, exist_ok=True)
    suffix = "android-debuggable.apk" if debuggable else store.suffix
    final = layout.out / f"{FILE_STEM}-{name}-{suffix}"
    shutil.copy2(built, final)
    digest = hashlib.sha256(final.read_bytes()).hexdigest()
    (layout.out / f"{final.name}.sha256").write_text(f"{digest}  {final.name}\n")
    if not debuggable:
        symbols.keep(layout, abis, layout.out / f"{final.stem}-symbols.zip")
    print(f"{final}\nsigner SHA-256 {signer}", flush=True)
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="tools.package.android", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )  # fmt: skip
    parser.add_argument("command", choices=("build",))
    parser.add_argument(
        "--store",
        choices=tuple(STORES),
        default="direct",
        help="direct: the APK GitHub releases carry (default); play: Google Play's app bundle",
    )
    parser.add_argument(
        "--debuggable",
        action="store_true",
        help="a debuggable APK under the release key, not published",
    )
    parser.add_argument(
        "--abi",
        choices=config.ABIS,
        help="with --debuggable: for this kind of processor alone (default: all of them)",
    )
    parser.add_argument(
        "--build-dir",
        default=str(config.DEFAULT_BUILD),
        help="where it builds (default build/android; ../android from build/agent-src)",
    )
    arguments = parser.parse_args(argv)
    if arguments.debuggable and arguments.store == "play":
        parser.error("Google Play takes no debuggable bundle")
    if arguments.abi and not arguments.debuggable:
        parser.error("--abi goes with --debuggable: what players get runs on every processor")
    abis = (arguments.abi,) if arguments.abi else config.ABIS
    return build(arguments.store, arguments.debuggable, Path(arguments.build_dir), abis)
