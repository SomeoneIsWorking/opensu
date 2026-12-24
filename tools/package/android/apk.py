"""The built APK checked before it leaves: its contents and the release key."""

import zipfile
from pathlib import Path
from types import ModuleType

from tools.package.android import config, contents


def inspect(
    apk: Path, layout: config.Layout, port: ModuleType, abis: tuple[str, ...] = config.ABIS
) -> str:
    """The signer's SHA-256; refuses missing contents, or a key not the release's."""
    with zipfile.ZipFile(apk) as archive:
        contents.require(archive, contents.LIBRARIES + contents.RUNNER_LIBRARIES, abis=abis)
        contents.require_windows_games(archive)
    signer = port.verify_apk_signature(apk, layout.sdk, config.BUILD_TOOLS, config.API_LEVEL)
    if signer.upper() != config.RELEASE_CERT_SHA256:
        raise config.refuse(f"{apk.name} is signed by {signer}, not the release key")
    return signer
