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
    "fumarole-e3aa195608dc-linux-x86_64.tar.xz",
    "acf1f373fa3a927fe5ca834c9fdaf7082dbb16f9873a121699dee6b329bfc445",
)


ANDROID = Release(
    "0.1.0",
    "fumarole-e3aa195608dc-android-arm64.tar.xz",
    "4740319d1385d47b9d2ab19c995fa191643c91b36766870539e6d8585d5e104d",
)


def place(folder: Path, downloads: Path, release: Release) -> Path:
    """Unpacks the release into `folder`/fumarole and returns that folder."""
    archive = fetch_verified(release.url, release.sha256, downloads / release.name)
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive) as tar:
        tar.extractall(folder, filter="data")
    return folder / "fumarole"
