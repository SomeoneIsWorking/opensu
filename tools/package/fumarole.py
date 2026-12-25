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
    "fumarole-335d4eef2751-linux-x86_64.tar.xz",
    "39f84838c30a5f11dd73347692d8f1d25c06b301d91ca64f3a93839da3fabf93",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-335d4eef2751-android-arm64.tar.xz",
    "36112fd64c32ea8dd5ea70498de90c6cb8f2bd4f5fac7817b649e8e1e606b04f",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
