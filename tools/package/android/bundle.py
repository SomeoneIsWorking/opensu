"""The built Google Play app bundle checked before it leaves: its contents, that nothing in it runs
a downloaded core, what its manifest must and must not say, and the upload key."""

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
# Google Play lets no app install or update itself, or fetch code to run.
FORBIDDEN = (
    "android.permission.REQUEST_INSTALL_PACKAGES",
    "SelfUpdateResult",
    "RetroActivity",
    "RetroService",
)
# The libraries' symbols, which Google Play keeps to read crashes with and gives no device.
SYMBOLS = "BUNDLE-METADATA/com.android.tools.build.debugsymbols/"


def require_manifest(archive: zipfile.ZipFile) -> None:
    manifest = archive.read(MANIFEST)
    absent = [text for text in REQUIRED if text.encode() not in manifest]
    if absent:
        raise config.refuse(f"{archive.filename}'s manifest lacks " + ", ".join(absent))
    present = [text for text in FORBIDDEN if text.encode() in manifest]
    if present:
        raise config.refuse(f"{archive.filename}'s manifest has " + ", ".join(present))


def is_native(archive: zipfile.ZipFile, name: str) -> bool:
    with archive.open(name) as member:
        return member.read(4) == b"\x7fELF"


def is_expected(name: str) -> bool:
    """Whether `name` is one of `contents.LIBRARIES` or its symbols."""
    file = Path(name).name
    return (file.removesuffix(".sym") if name.startswith(SYMBOLS) else file) in contents.LIBRARIES


def require_no_runner(archive: zipfile.ZipFile) -> None:
    """Refuses a bundle with any program or library beyond `contents.LIBRARIES`, the runner first of
    all: without it the shell knows no core (`EmulatorSetup::standard`) and downloads none."""
    foreign = [
        name for name in archive.namelist() if not is_expected(name) and is_native(archive, name)
    ]
    if foreign:
        raise config.refuse(f"{archive.filename} holds " + ", ".join(foreign))


def signer_of(printed: str) -> str | None:
    """The first certificate's SHA-256 in what `keytool -printcert` printed."""
    found = re.search(r"SHA256:\s*([0-9A-F:]{95})", printed)
    return found.group(1).replace(":", "") if found else None


def inspect(bundle: Path, java_home: Path) -> str:
    """The signer's SHA-256; refuses missing contents, a manifest Google Play would, a broken
    signature or a key not the upload key."""
    with zipfile.ZipFile(bundle) as archive:
        contents.require(archive, contents.LIBRARIES, "base/")
        require_no_runner(archive)
        require_manifest(archive)

    def run(tool: str, *arguments: str) -> str:
        return subprocess.run(
            [java_home / "bin" / tool, "-J-Duser.language=en", *arguments, bundle],
            capture_output=True, text=True, check=True,
        ).stdout  # fmt: skip

    if "jar verified." not in run("jarsigner", "-verify"):
        raise config.refuse(f"{bundle.name}'s signature does not verify")
    signer = signer_of(run("keytool", "-printcert", "-jarfile"))
    if signer != config.UPLOAD_CERT_SHA256:
        raise config.refuse(f"{bundle.name} is signed by {signer}, not the upload key")
    return signer
