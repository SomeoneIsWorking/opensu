---
id: 517
title: A Steam game installed through fumarole ignores the install folder set in Settings
status: investigating
symptom: Settings › Install folders names another drive, and the game still installs under ~/.local/share/fumarole/apps
state_items: []
tags: [install, fumarole, steam]
created: 2026-12-24
updated: 2026-12-24
---

# A Steam game installed through fumarole ignores the install folder set in Settings

Reported 2026-12-24 (Fedora): fumarole's games sit in the home drive although the Steam library is on another one, and
the two were asked to share a library (fumarole plan 31, `docs/plans/share-steams-library.md` there).

Cause: `app/installs.cpp` `Installs::start` hands Steam's client, Epic and GOG the folder `installFolders` gives, and
clears it for fumarole (`fumarole_.setFolder(std::nullopt)`), while Settings shows the folder as in force.

To do, with fumarole's `--library`: the Steam folder is a Steam library, passed to fumarole's install; Settings offers
the machine's libraries; a game installed there shows once, whichever of the two installed it. Fedora's Steam folder is
set to `/mnt/Boy/SteamLibrary` and everything else to `/mnt/Boy/Games`.

Built 2026-12-24: the install passes the folder as fumarole's `--into`, which shares a Steam library with Steam and keeps
games in any other folder; with none set, Settings shows Steam's own library. One install both have is one tile, and its
Game settings offer "Runs through" as for two copies. The folder stays a free pick, not a list of the libraries. Installed on Fedora and
the Ally with fumarole 37027af. Seen on Fedora on 2026-12-24
with I Am Fish, moved into `/mnt/Boy/SteamLibrary`: the search finds it once, installed. fumarole's other eight games there
are moved as well. Left: a game installed into the library from openSU, and Steam itself listing the moved games
with nothing to download.

The moved games started from openSU, each hidden and on a copy: Celeste comes to its title (it first showed a question to
install .NET, which was there before the move: fumarole issue 33, fixed in 53886ce). Zuma Deluxe, Zuma's
Revenge, Escape Goat, Dust and Snakebird come to their titles or first screens as well. Binary Domain starts and asks for
its configuration tool, which had never run here; fumarole issue 34 makes that tool a second way to start it. I Am Fish
comes to its menu and Hello Neighbor to its title.
