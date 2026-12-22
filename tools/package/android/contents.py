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


def require(archive: zipfile.ZipFile, names_wanted: tuple[str, ...], root: str = "") -> None:
    """Refuses an archive that lacks one of the libraries or an asset under `root`, or holds one of
    them a device with 16 KB pages cannot load."""
    names = set(archive.namelist())
    label = archive.filename
    libraries = [f"{root}lib/{abi}/{name}" for abi in config.ABIS for name in names_wanted]
    missing = [
        name for name in (*libraries, *(root + asset for asset in ASSETS)) if name not in names
    ]
    if missing:
        raise config.refuse(f"{label} lacks " + ", ".join(missing))
    narrow = tuple(f"{root}lib/{abi}/" for abi in ABIS_32)
    small = [
        name
        for name in libraries
        if not name.startswith(narrow) and load_alignment(archive.read(name)) < PAGE
    ]
    if small:
        raise config.refuse(f"{label}: not aligned for 16 KB pages: " + ", ".join(small))
