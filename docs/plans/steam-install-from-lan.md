---
id: 526
title: A Steam game installs from a paired openSU that has it
status: done
created: 2026-12-24
---

# A Steam game installs from a paired openSU that has it

Asked for by the user on 2026-12-24, while installing Hades on the tablet: Steam's own client takes a game's files from
another computer on the network that has it, which is faster than the internet, and openSU should do the same.

## What it does

An install or update of a Steam game through fumarole takes each piece of the game from a paired openSU on the network that
has the game installed, and from Steam only what that one does not have. Nothing is asked: it happens whenever such a
device is there, and the download's row names it. An older or modded copy there does no harm, as every piece is checked.

Decided with the user the same day: a Steam game's page gets no row of its own to copy it from the other device; Install is
the one way, and it does this by itself. Copying stays for games no store can install here, such as a games folder's.

## How

- Steam cuts a game's files into chunks of about 1 MB, each named in the game's manifest by the SHA-1 of its contents, with
  its file and offset. The manifest and the right to the game still come from Steam, for this device's own account.
- fumarole: `FUMAROLE_NEARBY` names a source, `http://127.0.0.1:<port>/<secret>`; an older fumarole ignores it. Before a chunk is fetched from Steam its bytes are asked
  for at `<source>/<path in the game>` as a range; they count only when their SHA-1 is the chunk's. A miss, a wrong piece or a
  failure is fetched from Steam as before, and a source that fails several times in a row is given up for that install.
- openSU: a paired device's installed games are known already (`remote_library`), and their files are read through the
  existing install file service (`/lan/roms/install`, `/lan/roms/chunk`, sealed). For the length of the install a server on
  this device's loopback, at an address nobody can guess, answers fumarole's ranges from it.
- Only for paired devices that share their library, as for their other files.

## Progress

All three are done (fumarole 8d9c088; `src/app/nearby_copy.*`), and the Copy row is gone for Steam games. Shown on
2026-12-24: Hades on the tablet, 11.7 of its 11.9 GB taken from the Fedora PC over Wi-Fi at about 30 MB/s, installed in
6 min 23 s. Steam's servers gave the same connection about 5 MB/s that hour, some 40 minutes for it. The download's row
and the game's page name the device: "31.6 MB of 103.7 MB · 5 s left · from fedora" on LIMBO's page on the tablet
(2026-12-25, 0.7.2-845), all of its 103.7 MB from the PC in about 8 s.

Zuma's Revenge (3620) then came from Steam's servers although the PC had it (22:35 the same day). The PC names an
install's system `linux` when Steam, not fumarole, installed it, and `NearbyCopy::through` wanted the system asked for,
without a word in the log. It now takes any copy of the game, as fumarole checks every piece, and says when it finds none.
It also asks for the installs alone (`/lan/roms/installed`): the listing it read before made the PC walk every ROM folder.

## Steps

1. fumarole's nearby source, with a test server for right, wrong, missing and failing pieces.
2. openSU's loopback source over the install file service, and the install that passes it.
3. The row says where the pieces come from. Shown: Hades on the tablet from the Fedora PC, with the time against Steam's.
