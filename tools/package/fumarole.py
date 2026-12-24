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
    "fumarole-5bd8ad70fda5-linux-x86_64.tar.xz",
    "98668be25eab316e4c92bb819f7b3e5d53b1baaf728090ccc3bb526429b44fc7",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-5bd8ad70fda5-android-arm64.tar.xz",
    "1ab60078d9cd8d51bc52d50ca2c560648c02556abf44d5a4b1d244a550bc75c7",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
