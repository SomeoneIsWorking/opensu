---
id: 634
title: The page doesn't say how to install a game's Windows build where it has a Mac one
status: investigating
symptom: Slay the Spire's page on the Mac offers no choice between its macOS and Windows builds
state_items: [S067]
tags: [ui, details, install, wine, mac]
created: 2026-12-29
updated: 2026-12-30
---

# The page doesn't say how to install a game's Windows build where it has a Mac one

Reported 2026-12-29 on the Mac, about Slay the Spire: the user found no way to install the Windows version, and wants it for this game
because fullscreen misbehaves in the macOS one.

The choice was a Build row in Game settings that the next Install followed. The user finds it strange to change a setting for that.

Wanted (2026-12-29, Mac): the page itself has "Install macOS" and "Install Windows", and "Play macOS" and "Play Windows" for whichever of
them are installed, both when both are. The Build row in Game settings goes.

Added the same day: installing one build must not remove the other. The user suggested sharing the files both have, through links or
something better. fumarole keeps each build in a folder of its own (its `docs/content.md`), so what replaces one is openSU's side.
Sharing: copy-on-write clones of identical files (APFS `clonefile`, `FICLONE` on Btrfs and XFS) take the space once and stay apart when
one build changes a file, which links do not.

## Cause

`library::Game` held one install per game, so the listing kept one of a game's two builds
(`fumarole_installs:parseInstalled` dropped the other, GOG's records replaced it) and the only place left for the
choice was a setting that the next install read. An uninstall through fumarole named no build, and that removes all.

## Fix, seen on the Mac in a hidden run

- A game stays one entry with one id, so its play time, art, favourites, settings and saves are the game's. Its
  second installed build is `Game::otherBuild`; the page, the menu, Downloads, Updates and Uninstall take the builds
  apart with `library/game_builds` (`buildsOf`, `buildKey`).
- The page has Play or Install per build, "macOS" (or "Linux") and "Windows", with the store beside it where another
  store has the game too. Update, Verify files and Uninstall are each build's own.
- The Build row is gone. **Make default (Windows)** under Versions on Game settings says which build a tile's Play and
  Install take; what the Build row was set to before counts as that.
- GOG's record keeps a build per system. Of a game with both, the Windows build installs in `<id>-windows` beside
  `<id>`; installs already there stay where they are.
- openSU passes `--os` to every fumarole install and to the uninstall of one build of two, and never asks for one to replace the other.
- Paired openSUs still see one game, the build that plays first there.

Where it applies:

- macOS: Steam games through fumarole, and GOG games. With the Steam app too, its macOS install and fumarole's Windows
  install are the two builds; "Runs through" stays for the same build installed by both.
- Linux: GOG games. The Steam client installs one build per game, picked by its compatibility tool, and fumarole
  installs only Windows builds there, so a Steam game's page offers no second Install; with a Linux and a Windows
  install both kept by fumarole, both play.
- Epic: Legendary's listing does not say which systems a game has builds for, so nothing changes.

To see on the Mac: Slay the Spire's page with neither, one and both builds, each Play, and one uninstalled with the
other left.

Seen on the Mac 2026-12-30 (38a16f084, hidden run, a library of its own): Slay the Spire with the Windows build has Play Windows and
Install macOS; Install macOS counts up on its own row and leaves the other playable; with both it has Play Windows and Play macOS, and More
has Uninstall for each, which names the build in its question. The macOS one uninstalled, the Windows one stayed. Terraria, with neither,
has Install macOS and Install Windows. Play Windows started the game; Play macOS was not pressed, as nothing diverts a Mac game's sound.
