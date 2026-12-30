"""Names and places of the macOS package."""

from dataclasses import dataclass
from pathlib import Path

from tools.check import macos
from tools.checkout import REPO
from tools.package import DISPLAY_NAME, FILE_STEM

APP_NAME = DISPLAY_NAME
ARCH = "arm64"
INFO_PLIST = REPO / "packaging" / "macos" / "Info.plist.in"
ICON_SVG = REPO / "assets" / "icons" / "opensu.svg"
# Contents/Resources/<ICON>.icns, which Info.plist's CFBundleIconFile names.
ICON = APP_NAME
# The iconset's sizes in points, each drawn at 1x and 2x, as iconutil takes them.
ICON_POINTS = (16, 32, 128, 256, 512)
# The executables CMake installs into Contents/MacOS.
EXECUTABLES = ("opensu", "opensu-retro")
# Where the Vulkan loader looks for drivers inside the running app's bundle.
ICD_FOLDER = Path("Resources", "vulkan", "icd.d")


@dataclass(frozen=True)
class Layout:
    """Everything the package writes, under the macOS build directory."""

    build_dir: Path

    @property
    def root(self) -> Path:
        return self.build_dir / "package"

    @property
    def stage(self) -> Path:
        return self.root / "stage"

    @property
    def app(self) -> Path:
        return self.stage / f"{APP_NAME}.app"

    @property
    def contents(self) -> Path:
        return self.app / "Contents"

    @property
    def out(self) -> Path:
        return self.root / "out"

    @property
    def downloads(self) -> Path:
        return self.root / "downloads"

    @property
    def smoke(self) -> Path:
        return self.root / "smoke"

    @property
    def iconset(self) -> Path:
        return self.root / f"{ICON}.iconset"

    @property
    def icon_renderer(self) -> Path:
        """src/svg's opensu-svg-png, which draws the iconset with the shell's rasteriser."""
        return self.build_dir / "cmake" / "src" / "svg" / "opensu-svg-png"

    @property
    def libraries(self) -> Path:
        """vcpkg's dylibs, which the app carries."""
        return macos.installed(self.build_dir) / macos.TRIPLET / "lib"

    @property
    def fake_core(self) -> Path:
        """The tests' fake libretro core, which the smoke run's runner draws."""
        return self.build_dir / "cmake" / "tests" / "retro" / "fake_core.dylib"

    def archive(self, version: str) -> Path:
        return self.out / f"{FILE_STEM}-{version}-macos-{ARCH}.zip"
