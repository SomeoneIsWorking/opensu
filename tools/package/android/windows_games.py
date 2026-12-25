"""What the APK from GitHub holds to play Windows games on arm64 (Google Play's has none of it):
fumarole as a program in the native library folder, its Windows files among the assets, and Wine's
own Activity, compiled from the pinned Wine for Android. Wine itself is downloaded in openSU."""

import shutil
from pathlib import Path

from tools.download import fetch_verified
from tools.package import fumarole
from tools.package.android import config

ABI = "arm64-v8a"
PROGRAM = "libfumarole.so"

# LGPL 2.1 or later: fetched into the staged project, never kept here.
WINE_COMMIT = "a8646b70bb49c699fd1f8151383f4369bd2d751f"
WINE_ACTIVITY = (
    "https://raw.githubusercontent.com/SomeoneIsWorking/wine/"
    f"{WINE_COMMIT}/dlls/wineandroid.drv/WineActivity.java"
)
WINE_ACTIVITY_SHA256 = "caa02d5d6518cad666a3b5a5b18384fd940529788aa97921af93cbe8eefba70a"


def stage(layout: config.Layout, project: Path) -> None:
    downloads = layout.sources / "downloads"
    direct = project / "app" / "src" / "direct"
    activity = fetch_verified(
        WINE_ACTIVITY, WINE_ACTIVITY_SHA256, downloads / f"WineActivity-{WINE_COMMIT[:12]}.java"
    )
    package = direct / "java" / "org" / "winehq" / "wine"
    package.mkdir(parents=True)
    shutil.copy2(activity, package / "WineActivity.java")

    assets = direct / "assets" / "opensu"
    home = fumarole.place(assets, downloads, fumarole.ANDROID)
    libraries = direct / "jniLibs" / ABI
    libraries.mkdir(parents=True)
    shutil.move(home / PROGRAM, libraries / PROGRAM)
