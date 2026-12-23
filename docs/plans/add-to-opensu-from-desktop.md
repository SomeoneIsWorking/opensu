---
id: 232
title: Add to openSU from the desktop
status: in-progress
created: 2026-12-06
updated: 2026-12-23
---

# Add to openSU from the desktop

The player, 2026-12-06 (Fedora desktop): an Add to openSU option on the desktop's right-click menu.

## Design

- In desktop mode, right-clicking a file in the file manager offers "Add to openSU": a game's
  program (a Windows `.exe`, a Linux program or script, an AppImage), a ROM, or a folder holding a
  game.
- It adds the game as Library › Add › Add a game does, through the same code, with the file filled
  in; a running openSU takes it at once, and one not running starts to take it.
- Installed with openSU (a KDE service menu), so it is there wherever openSU is.

## State

2026-12-23: built. `opensu --add <path>` hands the path to the running openSU or starts one with it, and goes
through Library › Add's own code (`OwnGamesController`); a KDE service menu
(`packaging/opensu-add.desktop.in`) offers it for programs, scripts, AppImages, ROMs and folders and is
installed with the desktop entry. Shown in a hidden run on Fedora through the same entry (`/game/add`): a file
openSU cannot play is refused with its reason, a game's folder opens the add screen filled in and is added, a
ROM is added. Waiting on one thing: right-click a game in Dolphin after the next install on Fedora and pick
Add to openSU.

2026-12-23: an AppImage, and an install under `lib/opensu` that updated itself, had no service menu, as only
an install script placed one. openSU now places it at its start in the player's own data folder, naming the
AppImage or `<prefix>/bin/opensu`, and keeps the path right after an update or a move
(`src/update/service_menu.*`; test `versioned_install`).
