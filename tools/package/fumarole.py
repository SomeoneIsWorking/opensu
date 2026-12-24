"""The fumarole a package of openSU carries: a pinned release, so the two always match."""

import tarfile
from dataclasses import dataclass
from pathlib import Path

from tools.download import fetch_verified

RELEASES = "https://github.com/SomeoneIsWorking/fumarole/releases/download"


@dataclass(frozen=True)
class Release:
    version: str
    name: str
    sha256: str

    @property
    def url(self) -> str:
        return f"{RELEASES}/v{self.version}/{self.name}"


LINUX = Release(
    "0.1.0",
    "fumarole-3b31d3db19cc-linux-x86_64.tar.xz",
    "7a201f1389fd2b94c01f9beb97cc8fb4a13920120a21d6604f5e234827dcb248",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-3b31d3db19cc-android-arm64.tar.xz",
    "79265de7afa15ab0f524ab2e644b69a56ddaf36290a8ad5c04774387f6c2c71f",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
