"""openSU's release packages, one module per platform: `appimage` (Linux), `windows`, `macos`
(the ad-hoc signed app) and `android` (the signed APK).
"""

from tools.checkout import REPO

# The name the player sees, which CMake reads from the same file.
DISPLAY_NAME = (REPO / "display-name.txt").read_text().strip()
# The start of every release file's name, without a space: GitHub turns one in an asset name into a
# dot.
FILE_STEM = DISPLAY_NAME.replace(" ", "")
