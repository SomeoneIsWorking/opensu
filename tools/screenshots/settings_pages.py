"""Pictures of pages of Settings, to look at a change of their design: one hidden openSU on a home of its own,
the machine's battery, Wi-Fi and controllers stood in for by OPENSU_BATTERY, OPENSU_WIFI and OPENSU_CONTROLLERS.

    uv run --frozen python -m tools.screenshots.settings_pages Controllers "Controllers/controller:stand-in:1" --out DIR

writes `1.png`, `2.png` and so on, one for each page, named as `POST /settings/open` takes them."""

import argparse
import json
import os
import shutil
import time
from pathlib import Path

from tools.screenshots.shell import HiddenShell, Profile, config_dir

REPO = Path(__file__).resolve().parents[2]
SCRATCH = REPO / "scratch" / "screenshots" / "settings-pages"
# The page's own movement ends well within this.
SETTLED = 1.5


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("pages", nargs="+")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument(
        "--opensu", type=Path, default=REPO / "build" / "check" / "cmake" / "src" / "opensu"
    )
    parser.add_argument(
        "--settings", type=json.loads, default={}, help="more of settings.json, as a JSON object"
    )
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    shutil.rmtree(SCRATCH, ignore_errors=True)
    home = Profile(SCRATCH / "home", SCRATCH / "steam", SCRATCH / "roms")
    home.prepare()
    kept = config_dir(home.home) / "settings.json"
    kept.write_text(json.dumps(json.loads(kept.read_text()) | args.settings))
    os.environ.setdefault("OPENSU_WIDTH", "1280")
    os.environ.setdefault("OPENSU_HEIGHT", "720")
    with HiddenShell(args.opensu, home, SCRATCH / "log") as shell:
        for number, page in enumerate(args.pages, 1):
            shell.post("/settings/open", page)
            time.sleep(SETTLED)
            (args.out / f"{number}.png").write_bytes(shell.frame())
    shutil.rmtree(SCRATCH)


if __name__ == "__main__":
    main()
