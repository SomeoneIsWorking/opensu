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
    "0.1.2",
    "fumarole-3e8c125d004e-macos-arm64.tar.xz",
    "4363a9ec1996cf6dfbedc5dec4b533bd7c8efb44ad976f5d8dba881408e04172",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
