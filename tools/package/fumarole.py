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
    "fumarole-8d9c088d159d-linux-x86_64.tar.xz",
    "0d5111dc83e12ffe1c38b00346ebb04c0238ef9d69f1d1e38d75b40433fb34c7",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-8d9c088d159d-android-arm64.tar.xz",
    "64971ae38f76fae93dd32f5e887d834f8e61d391f9bc4905326cdcdd38cbf76b",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
