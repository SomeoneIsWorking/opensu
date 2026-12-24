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
WINE_COMMIT = "547cf34391c98289cebdd105fd6387fa12cd7592"
WINE_ACTIVITY = (
    "https://raw.githubusercontent.com/SomeoneIsWorking/wine/"
    f"{WINE_COMMIT}/dlls/wineandroid.drv/WineActivity.java"
)
WINE_ACTIVITY_SHA256 = "ab46aa3ec69578efb7331c7058072375c39b9abd2c837e9fc9f84473c93d2560"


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
