---
id: 253
title: A Flatpak game installed while Painted Wall runs is not listed until a refresh
status: fixed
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

## Fix

`library::FlatpakWatch` (`src/library/flatpak_watch.*`) checks the modification times of both
exports' `applications` folders every 2 s; Flatpak adds or drops an app's link there. When one
changes, appears or goes, `ShellApp::serviceCatalog` calls `CatalogLoader::refresh(Source::Own)`,
which lists the player's own games again and leaves the other stores alone. Tests:
`flatpak_watch_test`, and `catalog_loader_test` (`refreshOneStore`).

Shown on Fedora 2026-12-08 in a hidden run on a fresh profile. A game's `.desktop` file was written
to the user export while Painted Wall ran:
- before it was written, searching "Watch Probe" found 0 games;
- 3 s after, the search found 1, "Watch Probe Quest";
- 3 s after the file was removed, the search found 0 again.
