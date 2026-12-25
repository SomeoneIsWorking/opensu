"""What the APK from GitHub holds to play Windows games on arm64 (Google Play's has none of it):
fumarole as a program in the native library folder, its Windows files among the assets, and Wine's
Java side, compiled from the pinned Wine for Android. Wine itself is downloaded in openSU."""

import shutil
from pathlib import Path

from tools.download import fetch_verified
from tools.package import fumarole
from tools.package.android import config

ABI = "arm64-v8a"
PROGRAM = "libfumarole.so"

# LGPL 2.1 or later: fetched into the staged project, never kept here.
WINE_COMMIT = "c921a10e8ca17dc30dea5dd53953aeab7350e887"
WINE_DESKTOP = (
    "https://raw.githubusercontent.com/SomeoneIsWorking/wine/"
    f"{WINE_COMMIT}/dlls/wineandroid.drv/WineDesktop.java"
)
WINE_DESKTOP_SHA256 = "50d0672c214913c43f14747a5dd703f09daae58f1283edc6cc872396f84d2260"


def stage(layout: config.Layout, project: Path) -> None:
    downloads = layout.sources / "downloads"
    direct = project / "app" / "src" / "direct"
    desktop = fetch_verified(
        WINE_DESKTOP, WINE_DESKTOP_SHA256, downloads / f"WineDesktop-{WINE_COMMIT[:12]}.java"
    )
    package = direct / "java" / "org" / "winehq" / "wine"
    package.mkdir(parents=True)
    shutil.copy2(desktop, package / "WineDesktop.java")

    assets = direct / "assets" / "opensu"
    home = fumarole.place(assets, downloads, fumarole.ANDROID)
    libraries = direct / "jniLibs" / ABI
    libraries.mkdir(parents=True)
    shutil.move(home / PROGRAM, libraries / PROGRAM)
