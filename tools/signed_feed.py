"""Signs the feeds openSU follows (src/net/signed_feed.hpp): JSON files its repositories publish.

    uv run --frozen python -m tools.signed_feed sign ../opensu-themes/index.json
    uv run --frozen python -m tools.signed_feed new-key

sign     writes the file's Ed25519 signature beside it (FILE.sig, base64). Run it after every
         change; an openSU ignores a file its signature does not fit. The emulators' release
         sources have a command of their own, which raises their revision too
         (tools.emulator_sources).
new-key  makes the signing key, refused when there is one, and prints the public half, which
         `feedKey` in src/net/signed_feed.hpp holds.

The key is `~/.config/opensu-signing/emulator-sources.pem` (`--key` for another), never in git.
Needs the openssl command.
"""

import argparse
import base64
import json
import subprocess
import tempfile
from pathlib import Path

SIGNATURE_SUFFIX = ".sig"
DEFAULT_KEY = Path.home() / ".config" / "opensu-signing" / "emulator-sources.pem"
# An Ed25519 public key's DER is a fixed header and then the key.
RAW_KEY_BYTES = 32


def signature(text: str, key: Path) -> str:
    """The base64 Ed25519 signature of `text`."""
    if not key.is_file():
        raise SystemExit(f"no signing key at {key}: `new-key` makes one, or name it with --key")
    with tempfile.NamedTemporaryFile() as message:
        message.write(text.encode())
        message.flush()
        raw = subprocess.run(
            ["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(key), "-in", message.name],
            check=True,
            capture_output=True,
        ).stdout
    return base64.b64encode(raw).decode()


def sign(file: Path, key: Path) -> None:
    """Signs `file` as it is."""
    text = file.read_text()
    revision = json.loads(text)["revision"]
    file.with_name(file.name + SIGNATURE_SUFFIX).write_text(signature(text, key) + "\n")
    print(f"signed {file.name} revision {revision}")


def public_half(key: Path) -> bytes:
    der = subprocess.run(
        ["openssl", "pkey", "-in", str(key), "-pubout", "-outform", "DER"],
        check=True,
        capture_output=True,
    ).stdout
    return der[-RAW_KEY_BYTES:]


def new_key(key: Path) -> bytes:
    """Makes the key `key` and gives its public half."""
    if key.exists():
        raise SystemExit(f"{key} is there already; an openSU in use trusts only its public half")
    key.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    pem = subprocess.run(
        ["openssl", "genpkey", "-algorithm", "ed25519"], check=True, capture_output=True
    ).stdout
    key.touch(mode=0o600)
    key.write_bytes(pem)
    return public_half(key)


def main() -> int:
    parser = argparse.ArgumentParser(
        prog="tools.signed_feed",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    commands = parser.add_subparsers(dest="command", required=True)
    signs = commands.add_parser("sign", help="write a feed's signature beside it")
    signs.add_argument("file", type=Path)
    makes = commands.add_parser("new-key", help="make the signing key")
    for command in (signs, makes):
        command.add_argument("--key", type=Path, default=DEFAULT_KEY, help="the private key (PEM)")
    args = parser.parse_args()
    if args.command == "sign":
        sign(args.file, args.key)
    else:
        print("{" + ", ".join(f"0x{byte:02x}" for byte in new_key(args.key)) + "}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
