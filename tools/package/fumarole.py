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
    "fumarole-1a45f33d284d-linux-x86_64.tar.xz",
    "bbf75a67dd68cb6c41bec5064a3bab48aab76bc6e02516f59816c1f9e478f488",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-1a45f33d284d-android-arm64.tar.xz",
    "238e3cb3ad54e8a6b498265842dc63b69e84f56496c36eb7ef76018717c883e6",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
