---
id: 526
title: A Steam game installs from a paired openSU that has it
status: in-progress
created: 2026-12-24
---

# A Steam game installs from a paired openSU that has it

Asked for by the user on 2026-12-24, while installing Hades on the tablet: Steam's own client takes a game's files from
another computer on the network that has it, which is faster than the internet, and openSU should do the same.

## What it does

An install or update of a Steam game through fumarole takes each piece of the game from a paired openSU on the network that
has the game installed, and from Steam only what that one does not have. Nothing is asked: it happens whenever such a
device is there, and the download's row names it. An older or modded copy there does no harm, as every piece is checked.

## How

- Steam cuts a game's files into chunks of about 1 MB, each named in the game's manifest by the SHA-1 of its contents, with
  its file and offset. The manifest and the right to the game still come from Steam, for this device's own account.
- fumarole: `install`, `update` and `verify` take `--nearby URL`. Before a chunk is fetched from Steam its bytes are asked
  for at `URL/<path in the game>` as a range; they count only when their SHA-1 is the chunk's. A miss, a wrong piece or a
  failure is fetched from Steam as before, and a source that fails several times in a row is given up for that install.
- openSU: a paired device's installed games are known already (`remote_library`), and their files are read through the
  existing install file service (`/lan/roms/install`, `/lan/roms/chunk`, sealed). For the length of the install a server on
  this device's loopback, at an address nobody can guess, answers fumarole's ranges from it.
- Only for paired devices that share their library, as for their other files.

## Steps

1. fumarole's `--nearby`, with a test server for right, wrong, missing and failing pieces.
2. openSU's loopback source over the install file service, and the install that passes it.
3. The row says where the pieces come from. Shown: Hades on the tablet from the Fedora PC, with the time against Steam's.
