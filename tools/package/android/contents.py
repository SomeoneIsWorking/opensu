"""What an APK and an app bundle must both hold: every ABI's libraries, each aligned for 16 KB
pages, and the assets."""

import struct
import zipfile

from tools.package.android import config

LIBRARIES = (
    "libmain.so",
    "libopensu-retro.so",
    "librashader.so",
    "libpyrowave-shared.so",
    "libSDL3.so",
    "libc++_shared.so",
)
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


def require(archive: zipfile.ZipFile, root: str = "") -> None:
    """Refuses an archive that lacks a library or asset under `root`, or holds a library a device
    with 16 KB pages cannot load."""
    names = set(archive.namelist())
    label = archive.filename
    libraries = [f"{root}lib/{abi}/{name}" for abi in config.ABIS for name in LIBRARIES]
    missing = [
        name for name in (*libraries, *(root + asset for asset in ASSETS)) if name not in names
    ]
    if missing:
        raise config.refuse(f"{label} lacks " + ", ".join(missing))
    small = [name for name in libraries if load_alignment(archive.read(name)) < PAGE]
    if small:
        raise config.refuse(f"{label}: not aligned for 16 KB pages: " + ", ".join(small))
