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
    "fumarole-c9981ca06587-linux-x86_64.tar.xz",
    "a7cf0f4fb44283be6c9d1b236ab446cb85d376c14649e010fc8cb03c5af864ce",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-c9981ca06587-android-arm64.tar.xz",
    "5f9c7750babc32f5b2b43f88085383a54fa444cbe452748035693dea8ab1ebba",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
