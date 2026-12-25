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
    "fumarole-716a32189187-linux-x86_64.tar.xz",
    "d37afd85cab4aa2634f2c34aca69b40797bd70b1b7120ab61cda7996f221502f",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-716a32189187-android-arm64.tar.xz",
    "d1c6b9db9dc729d32caeca18c7a05b6efd659e3fa1a64b51c09cc127af1cfee9",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
