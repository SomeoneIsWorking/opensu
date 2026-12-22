"""Draws the Android TV banner and Google Play's listing art from openSU's mark.

    uv run --frozen --group art python -m tools.package.android.art

The mark is assets/icons/opensu.svg and the name is set in Cal Sans. Writes
packaging/android/app/src/main/res/drawable-{xhdpi,xxxhdpi}/banner.png (320x180 and 640x360) and
packaging/android/play/{icon,feature-graphic,tv-banner}.png in the sizes Google Play asks for.
"""

import argparse
import io
import re
from pathlib import Path

import resvg_py
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont
from PIL import Image

from tools.checkout import REPO
from tools.package import DISPLAY_NAME

MARK = REPO / "assets" / "icons" / "opensu.svg"
FONT = REPO / "assets" / "CalSans-Regular.ttf"
RESOURCES = REPO / "packaging" / "android" / "app" / "src" / "main" / "res"
LISTING = REPO / "packaging" / "android" / "play"

GROUND = "#2A2632"
NAME = "#F4F1FA"
PLATE = "#F1F1F5"
# The plate spans 8 to 248 of the icon's 256.
PLATE_FROM, PLATE_SPAN = 8.0, 240.0


def mark() -> str:
    """The icon's gradient and four tiles, without the plate."""
    svg = MARK.read_text(encoding="utf-8")
    definitions = re.search(r"<defs>.*?</defs>", svg, re.DOTALL)
    tiles = re.findall(r'<rect x="(?:36|48|136)"[^>]*/>', svg)
    if definitions is None or len(tiles) != 5:
        raise SystemExit(f"{MARK.name} is not the mark this tool knows")
    return definitions.group(0) + "".join(tiles)


def wordmark() -> tuple[str, float, float]:
    """The name's outline in font units, baseline at 0, with its width and capitals' height."""
    font = TTFont(FONT)
    glyphs, names, widths = font.getGlyphSet(), font.getBestCmap(), font["hmtx"]
    outline, x = "", 0
    for letter in DISPLAY_NAME:
        name = names[ord(letter)]
        pen = SVGPathPen(glyphs)
        glyphs[name].draw(pen)
        outline += f'<path transform="translate({x} 0)" d="{pen.getCommands()}"/>'
        x += widths[name][0]
    return outline, x, font["OS/2"].sCapHeight


def banner(width: int, height: int) -> str:
    """The mark and the name side by side, centred on a dark ground."""
    size = height * 0.4
    outline, advance, capitals = wordmark()
    scale = size * 0.5 / capitals
    gap = size * 0.24
    left = (width - size - gap - advance * scale) / 2
    top = (height - size) / 2
    baseline = height / 2 + capitals * scale / 2
    fit = size / PLATE_SPAN
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}">'
        f'<rect width="{width}" height="{height}" fill="{GROUND}"/>'
        f'<g transform="translate({left} {top}) scale({fit}) '
        f'translate(-{PLATE_FROM} -{PLATE_FROM})">'
        f'<rect x="8" y="8" width="240" height="240" rx="56" fill="{PLATE}"/>'
        f"{mark()}</g>"
        f'<g fill="{NAME}" transform="translate({left + size + gap} {baseline}) '
        f'scale({scale} -{scale})">{outline}</g></svg>'
    )


def icon(size: int) -> str:
    """The mark on a full square: Google Play rounds the corners itself."""
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" '
        f'viewBox="0 0 256 256"><rect width="256" height="256" fill="{PLATE}"/>{mark()}</svg>'
    )


def write(path: Path, svg: str, mode: str = "RGB") -> None:
    """`svg` as a PNG: Google Play takes its graphics without alpha, but the icon with it."""
    path.parent.mkdir(parents=True, exist_ok=True)
    drawn = Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg))))
    drawn.convert(mode).save(path, optimize=True)
    print(path.relative_to(REPO))


def main() -> int:
    argparse.ArgumentParser(
        prog="tools.package.android.art",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    ).parse_args()
    write(RESOURCES / "drawable-xhdpi" / "banner.png", banner(320, 180))
    write(RESOURCES / "drawable-xxxhdpi" / "banner.png", banner(640, 360))
    write(LISTING / "icon.png", icon(512), "RGBA")
    write(LISTING / "feature-graphic.png", banner(1024, 500))
    write(LISTING / "tv-banner.png", banner(1280, 720))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
