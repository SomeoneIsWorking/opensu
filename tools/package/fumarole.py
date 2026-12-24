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
    "fumarole-4b4c063d201a-linux-x86_64.tar.xz",
    "627d1b98737f47c9ee6338ec37a1e585031d11aa5773f806e8d366423ad778c3",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-4b4c063d201a-android-arm64.tar.xz",
    "181d8634a2088b2fce3c2c85d731a2967db2db8ec42a22d41f3260c345fc044e",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
