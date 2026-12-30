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
    "0.1.3",
    "fumarole-7ca52feaaa60-linux-x86_64.tar.xz",
    "e3bdfa46e65b74a960e8b24e8c88c97a3a65119bc8cf72f70e317c30e1a858bd",
)


ANDROID = Release(
    "0.1.3",
    "fumarole-7ca52feaaa60-android-arm64.tar.xz",
    "8fd72d10565fde500c1b7feaa02aecb65825e38f8918d78a2fbe38560fe286e9",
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
