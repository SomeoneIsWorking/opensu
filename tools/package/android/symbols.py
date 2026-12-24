"""The libraries that turn a crash's addresses into lines, kept for each version players get.

The package holds stripped libraries. `llvm-symbolizer` and `ndk-stack` read the ones here:
`ndk-stack -sym <unzipped>/<abi> -dump <log>`.
"""

import zipfile
from pathlib import Path

from tools.package.android import config

LIBRARIES = ("libmain.so", "libopensu-retro.so")


def keep(layout: config.Layout, abis: tuple[str, ...], target: Path) -> Path:
    """Writes `target`: each ABI's unstripped libraries, under the ABI's name."""
    # Their debug information is compressed already.
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for abi in abis:
            for name in LIBRARIES:
                archive.write(layout.native_dir(abi) / "src" / name, f"{abi}/{name}")
    return target
