---
id: 197
title: The LAN lists show a removed Zelda 3D build and miss the new one
status: open
created: 2026-12-03
updated: 2026-12-08
---

# The LAN lists show a removed Zelda 3D build and miss the new one

Reported 2026-12-03 (Fedora desktop): the zelda3d-revamped entry is missing here, and Bazzite and
macOS still show z3d (the macOS copy was deleted to free disk space)

## Observed

- Fedora does not list the zelda3d-revamped entry.
- The Ally (bazzite) and the Mac still list z3d, though it was deleted from the Mac.

## Expected

Each Painted Wall lists the zelda3d-revamped entry, and a game deleted on a machine leaves its list
and the lists of the PCs that show it.

## Cause

- Fedora's games folder holds `z3d.desktop`, `xmen2-port.desktop` and `pvz1.desktop`, each
  `Exec=~/.local/bin/uv run …`. A shortcut's entry file is its program, and
  `src/library/own_games.cpp:Provider::list` dropped a found game whose file an earlier entry had,
  so only the first `uv` shortcut was listed. It now drops one only when the command is the same too
  (test: `shortcutsSharingAProgramAreEachListed`).
- The Ally's z3d was its own local build, since removed; the Mac's entry is the record of a deleted
  file. `own_games.cpp:gameOf` keeps a record installed when its file is gone, and
  `SharedLibrary::share` shared installed games, so a removed shortcut went on being listed to
  paired PCs. `src/lan/shared_library.cpp:SharedLibrary::share` now leaves out a shortcut whose file
  is gone (test: `pairedNodesListEachOthersGames`); a ROM without an emulator on the host is still
  shared, its file there for a guest's own emulator. Fedora shares the same 162 games as before
  (none of its shortcuts has lost its file); to be shown on the Mac, whose z3d record should leave
  the other PCs' lists once its Painted Wall runs this build.
