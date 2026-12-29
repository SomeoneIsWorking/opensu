"""Pictures of interface themes for their pages in the opensu-themes repository: Home, Library, a
game's page and Settings in each theme, on the player's own library. A theme with a light and a
dark side is shown on both. openSU runs hidden on copies of the player's settings, so a running
openSU and the player's files stay as they are. Look at every picture before publishing it.

    uv run --frozen --group art python -m tools.screenshots.theme_pages THEME_DIR... --out DIR

writes `<id>-<scene>.jpg`, or `<id>-light-<scene>.jpg` and `<id>-dark-<scene>.jpg`, 1280x720."""

import argparse
import io
import json
import shutil
import time
from dataclasses import dataclass
from pathlib import Path

from PIL import Image

from tools.screenshots.shell import HiddenShell, RealHome

REPO = Path(__file__).resolve().parents[2]
SCRATCH = REPO / "scratch" / "screenshots" / "theme-pages"
SIZE = (1280, 720)
QUALITY = 88
# What the player chose over a theme; null shows the theme's own.
PLAYERS_LOOK = ("interfaceStyles", "iconSize", "gameColours", "uiScale")


@dataclass(frozen=True)
class ThemedHome(RealHome):
    """The player's own home, with openSU's assets read from `assets`."""

    assets: Path

    def environment(self) -> dict[str, str]:
        width, height = SIZE
        return super().environment() | {
            "OPENSU_ASSETS": str(self.assets),
            "OPENSU_WIDTH": str(width),
            "OPENSU_HEIGHT": str(height),
            "OPENSU_DISPLAY_SCALE": "1",
        }


def assets_with(themes: list[Path], shipped: Path, into: Path) -> Path:
    """`shipped` by links, with `themes` among its interface themes."""
    folder = into / "interface-themes"
    folder.mkdir(parents=True)
    for entry in shipped.iterdir():
        if entry.name != folder.name:
            (into / entry.name).symlink_to(entry)
    for theme in [*(shipped / folder.name).iterdir(), *themes]:
        (folder / theme.name).symlink_to(theme)
    return into


def sides_of(theme: Path) -> tuple[str, ...]:
    """`light` and `dark` for a theme with two sides, else one side without a name."""
    manifest = json.loads((theme / "theme.json").read_text())
    return ("light", "dark") if "dark" in manifest else ("",)


def _settled(shell: HiddenShell, timeout: float = 90.0) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        time.sleep(1)
        state = shell.state()
        waiting = state["libraryLoading"] or state["artworkPending"] or state["imagesPending"]
        if state["installed"] and not waiting:
            # The focus and page animations.
            time.sleep(2)
            return
    raise RuntimeError(f"openSU still loaded pictures after {timeout}s")


def photograph(shell: HiddenShell, name: str, game: str, out: Path) -> None:
    def keep(scene: str) -> None:
        _settled(shell)
        path = out / f"{name}-{scene}.jpg"
        picture = Image.open(io.BytesIO(shell.frame())).convert("RGB")
        picture.save(path, quality=QUALITY, optimize=True)
        print(path, flush=True)

    shell.post("/tab", "home")
    keep("home")
    shell.post("/tab", "library")
    keep("library")
    shell.post("/details/open", game)
    keep("details")
    shell.press("b")
    shell.post("/settings/open", "Appearance")
    keep("settings")
    shell.press("b")


def main() -> int:
    parser = argparse.ArgumentParser(
        prog="python -m tools.screenshots.theme_pages",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("themes", nargs="+", type=Path, help="the themes' folders")
    parser.add_argument("--out", required=True, type=Path, help="where the pictures go")
    parser.add_argument("--game", required=True, help="the game id whose page is shown")
    parser.add_argument("--opensu", required=True, type=Path, help="the openSU executable")
    parser.add_argument("--assets", required=True, type=Path, help="its share/opensu folder")
    args = parser.parse_args()
    if SCRATCH.exists():
        shutil.rmtree(SCRATCH)
    args.out.mkdir(parents=True, exist_ok=True)
    themes = [theme.resolve() for theme in args.themes]
    home = ThemedHome(assets_with(themes, args.assets.resolve(), SCRATCH / "assets"))
    with HiddenShell(args.opensu.resolve(), home, SCRATCH / "opensu.log") as shell:
        _settled(shell)
        for theme in themes:
            for side in sides_of(theme):
                chosen: dict[str, object] = dict.fromkeys(PLAYERS_LOOK)
                chosen |= {
                    "interfaceTheme": theme.name,
                    "darkMode": side == "dark" if side else None,
                }
                shell.post("/settings", json.dumps(chosen))
                photograph(shell, "-".join(filter(None, (theme.name, side))), args.game, args.out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
