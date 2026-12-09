"""openSU's release packages, one module per platform: `appimage` (Linux), `windows`, `macos`
(the ad-hoc signed app) and `android` (the signed APK).
"""

import re

from tools.checkout import REPO


def _display_name() -> str:
    """The name the player sees, from its one definition in CMakeLists.txt."""
    found = re.search(r'^set\(OPENSU_DISPLAY_NAME "([^"]+)"\)$',
                      (REPO / "CMakeLists.txt").read_text(), re.MULTILINE)  # fmt: skip
    if found is None:
        raise RuntimeError('CMakeLists.txt has no `set(OPENSU_DISPLAY_NAME "...")` line')
    return found.group(1)


DISPLAY_NAME = _display_name()
# The start of every release file's name, without a space: GitHub turns one in an asset name into a
# dot.
FILE_STEM = DISPLAY_NAME.replace(" ", "")
