---
id: 609
title: Search does not find an installed fan port
status: resolved
symptom: searching "zelda3d" or "zelda revamped" says "Nothing matches" although Zelda3D Revamped is installed
state_items: []
tags: [library, search]
created: 2026-12-29
updated: 2026-12-29
---

# Search does not find an installed fan port

Reported 2026-12-29 with two screenshots; they do not say whether it was the PC or the Ally.

Two causes:

- On the PC the port was not in the library. openSU read `~/.local/share/applications` only to name games it had found
  elsewhere. The port's shortcut in the games folder is a link to a desktop entry that has since been renamed, so it
  leads nowhere. The Ally keeps the port in its games folder, where the scan finds it.
- `matchRank` (`src/library/text_fold.cpp`) looked for the whole search as one piece, so "zelda revamped" missed
  "Zelda3D: Revamped".

Later the same day "dusklight" was found missing too: its entry names no box art, so listing only entries that do was not
enough.

Fix: an entry in the applications folder that is a game is listed by itself, unless its program is gone or the library
has it already by command or name (`Entry::saysGame`, `addDeclared`, `src/library/own_games.cpp`). Emulators, stores, a
store's own shortcuts and openSU are left out. Games the distribution installs in `/usr/share/applications` are not read. A search also matches when every word is somewhere in the titles of a
game's versions, in any order, after every match of the whole phrase.
