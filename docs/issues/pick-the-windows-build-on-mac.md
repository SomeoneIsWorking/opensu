---
id: 634
title: The page doesn't say how to install a game's Windows build where it has a Mac one
status: open
symptom: Slay the Spire's page on the Mac offers no choice between its macOS and Windows builds
state_items: [S067]
tags: [ui, details, install, wine, mac]
created: 2026-12-29
updated: 2026-12-29
---

# The page doesn't say how to install a game's Windows build where it has a Mac one

Reported 2026-12-29 on the Mac, about Slay the Spire: the user found no way to install the Windows version, and wants it for this game
because fullscreen misbehaves in the macOS one.

The choice exists as a Build row in Game settings that the next Install follows. The user finds it strange to change a setting for that.

Wanted (2026-12-29, Mac): the page itself has "Install macOS" and "Install Windows", and "Play macOS" and "Play Windows" for whichever of
them are installed, both when both are. The Build row in Game settings goes.

Added the same day: installing one build must not remove the other. The user suggested sharing the files both have, through links or
something better. fumarole keeps each build in a folder of its own (its `docs/content.md`), so what replaces one is openSU's side.
Sharing: copy-on-write clones of identical files (APFS `clonefile`, `FICLONE` on Btrfs and XFS) take the space once and stay apart when
one build changes a file, which links do not.
