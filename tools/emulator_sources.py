"""Signs assets/emulator_sources.json, the emulators' release sources openSU also follows as a feed
(src/library/emulator_sources.hpp): `uv run --frozen python -m tools.emulator_sources sign`.

sign     raises the file's revision past the last commit's when its sources changed, and writes its
         signature beside it (tools/signed_feed.py, which also makes the key). Run it after every
         edit; openSUs follow the pair on main.
"""

import argparse
import json
import re
import subprocess
from pathlib import Path

from tools import signed_feed
from tools.checkout import REPO

SOURCES = Path("assets") / "emulator_sources.json"
REVISION = re.compile(r'("revision":\s*)(\d+)')


def next_revision(text: str, committed: str | None) -> str:
    """`text` with a revision above the `committed` file's when its sources differ from it."""
    revision = int(json.loads(text)["revision"])
    if committed is None:
        return text
    before = json.loads(committed)
    if json.loads(text)["sources"] == before["sources"]:
        return committed
    if revision > before["revision"]:
        return text
    return REVISION.sub(rf"\g<1>{before['revision'] + 1}", text, count=1)


def committed_sources() -> str | None:
    """The file as the last commit has it; None before it is in one."""
    shown = subprocess.run(
        ["git", "-C", str(REPO), "show", f"HEAD:{SOURCES.as_posix()}"],
        check=False,
        capture_output=True,
        text=True,
    )
    return shown.stdout if shown.returncode == 0 else None


def sign(key: Path) -> None:
    file = REPO / SOURCES
    file.write_text(next_revision(file.read_text(), committed_sources()))
    signed_feed.sign(file, key)


def main() -> int:
    parser = argparse.ArgumentParser(
        prog="tools.emulator_sources",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("command", choices=("sign",))
    parser.add_argument(
        "--key", type=Path, default=signed_feed.DEFAULT_KEY, help="the private key (PEM)"
    )
    sign(parser.parse_args().key)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
