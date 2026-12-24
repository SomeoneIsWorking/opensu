"""What an APK and an app bundle must both hold: every ABI's libraries, the 64-bit ones
aligned for 16 KB pages, and the assets."""

import struct
import zipfile

from tools.package.android import config

LIBRARIES = (
    "libmain.so",
    "libpyrowave-shared.so",
    "libSDL3.so",
    "libc++_shared.so",
)
# What loads and runs a libretro core; no store that forbids fetched code gets them.
RUNNER_LIBRARIES = ("libopensu-retro.so", "librashader.so")
# 32-bit Android has 4 KB pages only.
ABIS_32 = ("armeabi-v7a",)
ASSETS = ("assets/opensu/emulators.json", "assets/opensu/CalSans-Regular.ttf")
# What starts Windows games, on the one ABI Wine for Android has.
WINDOWS_GAMES = (
    "lib/arm64-v8a/libfumarole.so",
    "assets/opensu/fumarole/windows/fumarole-launch.exe",
    "assets/opensu/fumarole/LICENSES.txt",
)
PAGE = 16 * 1024
PT_LOAD = 1


def load_alignment(library: bytes) -> int:
    """The least alignment of a 64-bit little-endian ELF library's loaded segments; 0 for a file
    that is none or loads nothing."""
    if library[:6] != b"\x7fELF\x02\x01":
        return 0
    (table,) = struct.unpack_from("<Q", library, 32)
    size, count = struct.unpack_from("<HH", library, 54)
    headers = (table + index * size for index in range(count))
    return min(
        (
            struct.unpack_from("<Q", library, header + 48)[0]
            for header in headers
            if struct.unpack_from("<I", library, header)[0] == PT_LOAD
        ),
        default=0,
    )


def _refuse_missing(archive: zipfile.ZipFile, wanted: tuple[str, ...]) -> None:
    missing = sorted(set(wanted) - set(archive.namelist()))
    if missing:
        raise config.refuse(f"{archive.filename} lacks " + ", ".join(missing))


def require_windows_games(archive: zipfile.ZipFile) -> None:
    _refuse_missing(archive, WINDOWS_GAMES)


def require(
    archive: zipfile.ZipFile,
    names_wanted: tuple[str, ...],
    root: str = "",
    abis: tuple[str, ...] = config.ABIS,
) -> None:
    """Refuses an archive that lacks one of the libraries or an asset under `root`, or holds one of
    them a device with 16 KB pages cannot load."""
    label = archive.filename
    libraries = [f"{root}lib/{abi}/{name}" for abi in abis for name in names_wanted]
    _refuse_missing(archive, (*libraries, *(root + asset for asset in ASSETS)))
    narrow = tuple(f"{root}lib/{abi}/" for abi in ABIS_32)
    small = [
        name
        for name in libraries
        if not name.startswith(narrow) and load_alignment(archive.read(name)) < PAGE
    ]
    if small:
        raise config.refuse(f"{label}: not aligned for 16 KB pages: " + ", ".join(small))
