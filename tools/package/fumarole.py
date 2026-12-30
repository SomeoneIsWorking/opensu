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
    "0.1.4",
    "fumarole-a3ffffdb6571-linux-x86_64.tar.xz",
    "b2a08557f83d4312337d61064557f67149427936caa1f18458047e8f6864c8d9",
)


ANDROID = Release(
    "0.1.4",
    "fumarole-a3ffffdb6571-android-arm64.tar.xz",
    "deb40b3fe4a3cc04fe3ee91911fe4678f3674666c06e97ed197a2cd396513cc8",
)


MACOS = Release(
    "0.1.4",
    "fumarole-a3ffffdb6571-macos-arm64.tar.xz",
    "ed90bb3c69e7dd1ce3763afe609720030f5f4dfb6374df25ac3de6d70b301144",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
