"""The built Google Play app bundle checked before it leaves: its contents, what its manifest must
and must not say, and the release key."""

import re
import subprocess
import zipfile
from pathlib import Path

from tools.package.android import config, contents

# The manifest in a bundle is a protocol buffer, whose strings are plain UTF-8.
MANIFEST = "base/manifest/AndroidManifest.xml"
REQUIRED = (
    "android.intent.category.LEANBACK_LAUNCHER",
    "android.software.leanback",
    "banner",
)
# Google Play lets no app install or update itself.
FORBIDDEN = ("android.permission.REQUEST_INSTALL_PACKAGES", "SelfUpdateResult")


def require_manifest(archive: zipfile.ZipFile) -> None:
    manifest = archive.read(MANIFEST)
    absent = [text for text in REQUIRED if text.encode() not in manifest]
    if absent:
        raise config.refuse(f"{archive.filename}'s manifest lacks " + ", ".join(absent))
    present = [text for text in FORBIDDEN if text.encode() in manifest]
    if present:
        raise config.refuse(f"{archive.filename}'s manifest has " + ", ".join(present))


def signer_of(printed: str) -> str | None:
    """The first certificate's SHA-256 in what `keytool -printcert` printed."""
    found = re.search(r"SHA256:\s*([0-9A-F:]{95})", printed)
    return found.group(1).replace(":", "") if found else None


def inspect(bundle: Path, java_home: Path) -> str:
    """The signer's SHA-256; refuses missing contents, a manifest Google Play would, a broken
    signature or a key not the release's."""
    with zipfile.ZipFile(bundle) as archive:
        contents.require(archive, "base/")
        require_manifest(archive)

    def run(tool: str, *arguments: str) -> str:
        return subprocess.run(
            [java_home / "bin" / tool, "-J-Duser.language=en", *arguments, bundle],
            capture_output=True, text=True, check=True,
        ).stdout  # fmt: skip

    if "jar verified." not in run("jarsigner", "-verify"):
        raise config.refuse(f"{bundle.name}'s signature does not verify")
    signer = signer_of(run("keytool", "-printcert", "-jarfile"))
    if signer != config.RELEASE_CERT_SHA256:
        raise config.refuse(f"{bundle.name} is signed by {signer}, not the release key")
    return signer
