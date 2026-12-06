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
  `SharedLibrary::share` shares installed games; no reproduction yet, left open.
