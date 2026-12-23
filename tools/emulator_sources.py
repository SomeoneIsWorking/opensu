"""Signs assets/emulator_sources.json, the emulators' release sources openSU also follows as a feed
(src/library/emulator_sources.hpp): `uv run --frozen python -m tools.emulator_sources sign`.

sign     raises the file's revision past the last commit's when its sources changed, and writes its
         Ed25519 signature beside it (emulator_sources.json.sig, base64). Run it after every edit;
         openSUs follow the pair on main.
new-key  makes the signing key, refused when there is one, and prints the public half, which
         `sourceKey` in src/library/emulator_sources.hpp holds.

The key is `~/.config/opensu-signing/emulator-sources.pem` (`--key` for another), never in git.
Needs the openssl command.
"""

import argparse
import base64
import json
import re
import subprocess
import tempfile
from pathlib import Path

from tools.checkout import REPO

SOURCES = Path("assets") / "emulator_sources.json"
SIGNATURE_SUFFIX = ".sig"
DEFAULT_KEY = Path.home() / ".config" / "opensu-signing" / "emulator-sources.pem"
REVISION = re.compile(r'("revision":\s*)(\d+)')
# An Ed25519 public key's DER is a fixed header and then the key.
RAW_KEY_BYTES = 32


def next_revision(text: str, committed: str | None) -> str:
    """`text` with a revision above the `committed` file's when its sources differ from it."""
    revision = int(json.loads(text)["revision"])
    if committed is None:
        return text
    before = json.loads(committed)
    if json.loads(text)["sources"] == before["sources"]:
        return committed
    if revision > before["revision"]:
        return text
    return REVISION.sub(rf"\g<1>{before['revision'] + 1}", text, count=1)


def signature(text: str, key: Path) -> str:
    """The base64 Ed25519 signature of `text`."""
    with tempfile.NamedTemporaryFile() as message:
        message.write(text.encode())
        message.flush()
        raw = subprocess.run(
            ["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(key), "-in", message.name],
            check=True,
            capture_output=True,
        ).stdout
    return base64.b64encode(raw).decode()


def committed_sources() -> str | None:
    """The file as the last commit has it; None before it is in one."""
    shown = subprocess.run(
        ["git", "-C", str(REPO), "show", f"HEAD:{SOURCES.as_posix()}"],
        check=False,
        capture_output=True,
        text=True,
    )
    return shown.stdout if shown.returncode == 0 else None


def sign(key: Path) -> None:
    if not key.is_file():
        raise SystemExit(f"no signing key at {key}: `new-key` makes one, or name it with --key")
    file = REPO / SOURCES
    text = next_revision(file.read_text(), committed_sources())
    file.write_text(text)
    file.with_name(file.name + SIGNATURE_SUFFIX).write_text(signature(text, key) + "\n")
    print(f"signed {SOURCES} revision {json.loads(text)['revision']}")


def new_key(key: Path) -> None:
    if key.exists():
        raise SystemExit(f"{key} is there already; an openSU in use trusts only its public half")
    key.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    pem = subprocess.run(
        ["openssl", "genpkey", "-algorithm", "ed25519"], check=True, capture_output=True
    ).stdout
    key.touch(mode=0o600)
    key.write_bytes(pem)
    der = subprocess.run(
        ["openssl", "pkey", "-in", str(key), "-pubout", "-outform", "DER"],
        check=True,
        capture_output=True,
    ).stdout
    print("{" + ", ".join(f"0x{byte:02x}" for byte in der[-RAW_KEY_BYTES:]) + "}")


def main() -> int:
    parser = argparse.ArgumentParser(
        prog="tools.emulator_sources",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("command", choices=("sign", "new-key"))
    parser.add_argument("--key", type=Path, default=DEFAULT_KEY, help="the private key (PEM)")
    args = parser.parse_args()
    {"sign": sign, "new-key": new_key}[args.command](args.key)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
