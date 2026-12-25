"""Makes the release index openSU reads instead of asking GitHub's API for each project
(src/library/release_index.hpp): `uv run --frozen python -m tools.release_index make --out FILE`.

make     Asks for the newest release of every GitHub address named in src/ and assets/ and writes
         them to FILE as {"made": <Unix time>, "releases": {<address>: <the API's answer>}}, with
         only the fields openSU reads. A project that does not answer is left out and named; openSU
         then asks for that one itself.
publish  The same, then puts the file on the `release-index` branch of `origin` as its only commit.

GITHUB_TOKEN, or else `gh auth token`, gives the requests an account and its higher limit.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ADDRESS = re.compile(r"https://api\.github\.com/repos/[\w.-]+/[\w.-]+/releases[\w./-]*")
RELEASE_FIELDS = ("tag_name", "published_at", "draft", "prerelease")
ASSET_FIELDS = ("id", "name", "size", "browser_download_url", "digest")
NEWEST = 10
"""Releases kept of an address that lists them all, beside the newest of each kind."""
NUMBER = re.compile(r"\b[0-9a-f]{7,40}\b|\d+")
"""What differs between the tags of one kind of release: a version's numbers, a commit."""
BRANCH = "release-index"
FILE = "releases.json"


def addresses(repo: Path) -> list[str]:
    """Every release address openSU's sources and assets name."""
    files = [
        *(repo / "src").rglob("*.hpp"),
        *(repo / "src").rglob("*.cpp"),
        *(repo / "assets").glob("*.json"),
    ]
    return sorted({found for file in files for found in ADDRESS.findall(file.read_text())})


def newest(listed: list[dict[str, object]]) -> list[dict[str, object]]:
    """The published releases to keep, last published first: a project that publishes several kinds
    (wine-arm64-<commit>, GE-Proton11-12-macos-14) keeps the newest of each."""
    published = [release for release in listed if not release.get("draft")]
    published.sort(key=lambda release: str(release.get("published_at") or ""), reverse=True)
    kinds: set[str] = set()
    kept = []
    for at, release in enumerate(published):
        kind = NUMBER.sub("#", str(release.get("tag_name")))
        if at < NEWEST or kind not in kinds:
            kept.append(release)
        kinds.add(kind)
    return kept


def trimmed(answer: object) -> object:
    """The API's answer with only the fields openSU reads."""
    if isinstance(answer, list):
        return [trimmed(release) for release in newest(answer)]
    if not isinstance(answer, dict) or not isinstance(answer.get("assets"), list):
        raise ValueError("the answer is not a release")
    release = {field: answer[field] for field in RELEASE_FIELDS if field in answer}
    release["assets"] = [
        {field: asset[field] for field in ASSET_FIELDS if field in asset}
        for asset in answer["assets"]
    ]
    return release


def token() -> str:
    given = os.environ.get("GITHUB_TOKEN", "")
    if given:
        return given
    asked = subprocess.run(["gh", "auth", "token"], check=True, capture_output=True, text=True)
    return asked.stdout.strip()


def ask(address: str, account: str) -> object:
    # GitHub gives 30 releases of a list unless asked for more.
    request = urllib.request.Request(
        address + "?per_page=100" if address.endswith("/releases") else address,
        headers={"Accept": "application/vnd.github+json", "Authorization": f"Bearer {account}"},
    )
    with urllib.request.urlopen(request, timeout=30) as answer:
        return trimmed(json.load(answer))


def index(repo: Path, account: str) -> dict[str, object]:
    def one(address: str) -> tuple[str, object | None]:
        try:
            return address, ask(address, account)
        except (OSError, ValueError, urllib.error.URLError) as refused:
            print(f"left out {address}: {refused}", file=sys.stderr)
            return address, None

    with ThreadPoolExecutor(max_workers=4) as pool:
        releases = {name: body for name, body in pool.map(one, addresses(repo)) if body is not None}
    if not releases:
        raise SystemExit("no project answered")
    return {"made": int(time.time()), "releases": releases}


def make(repo: Path, out: Path) -> None:
    made = index(repo, token())
    out.write_text(json.dumps(made, separators=(",", ":"), sort_keys=True))
    print(f"{out}: {len(made['releases'])} projects, {out.stat().st_size} bytes")


def publish(repo: Path) -> None:
    def git(*args: str, given: str | None = None) -> str:
        done = subprocess.run(
            ["git", "-C", str(repo), *args],
            input=given,
            check=True,
            stdout=subprocess.PIPE,
            text=True,
        )
        return done.stdout.strip()

    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / FILE
        make(repo, file)
        blob = git("hash-object", "-w", str(file))
    tree = git("mktree", given=f"100644 blob {blob}\t{FILE}\n")
    commit = git("commit-tree", tree, "-m", "chore(release-index): the newest releases")
    git("push", "--force", "origin", f"{commit}:refs/heads/{BRANCH}")
    print(f"published as {commit[:12]} on {BRANCH}")


def main() -> None:
    parser = argparse.ArgumentParser(
        prog="tools.release_index",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("make", help="write the index to a file").add_argument(
        "--out", type=Path, required=True, metavar="FILE"
    )
    commands.add_parser("publish", help="put the index on its branch")
    args = parser.parse_args()
    repo = Path(__file__).resolve().parent.parent
    if args.command == "make":
        make(repo, args.out)
    else:
        publish(repo)


if __name__ == "__main__":
    main()
