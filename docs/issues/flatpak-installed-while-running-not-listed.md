---
id: 253
title: A Flatpak game installed while Painted Wall runs is not listed until a refresh
status: open
created: 2026-12-08
updated: 2026-12-08
---

# A Flatpak game installed while Painted Wall runs is not listed until a refresh

Seen 2026-12-08 on the Ally (found by the prism-pad agent, not the player): the Prism fork's
Flatpak, installed at 16:08 into the user installation with its "Prism Launcher (Controller)" entry
in `~/.local/share/flatpak/exports/share/applications`, was not found by search on the Painted Wall
started at 15:57. After a restart at 16:20 it was listed (`own:folder-7efbaa757dc66297`).

Cause: `library::folder::flatpakGames` (`src/library/game_folder.cpp`) reads the Flatpak exports
only when the library is scanned, at start or on Home's Refresh library; nothing notices a new
export. Expected: a game installed from Discover or `flatpak install` shows up without a refresh,
as a game copied into a game folder should. Proper fix: the library's scan owner watches the two
export folders (`flatpakExports`) and rescans the Flatpak games when they change.
