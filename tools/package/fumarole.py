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
    "fumarole-05b1a95f4e89-linux-x86_64.tar.xz",
    "3a8cb63ee8e4fb21dd24d7fb981174fad05d94f84aeb26a19da2be4ee3895789",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-05b1a95f4e89-android-arm64.tar.xz",
    "74f36c13d172c8424cbcf1ed3182683542096a9393311b85b57abf39b4a00703",
)


MACOS = Release(
    "0.1.1",
    "fumarole-0e627c4af5fa-macos-arm64.tar.xz",
    "b1b0559d1f3c9a5de35992e65bd81783a0442be4944aee9cbc607e6357f898fe",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
