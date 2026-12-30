---
id: 656
title: OpenGL games draw through Metal on the Mac
status: open
symptom: Slay the Spire's Windows version shows a black screen on the Mac
state_items: []
tags: [wine, launch, mac, game-fixes, opengl]
created: 2026-12-30
updated: 2026-12-30
---

# OpenGL games draw through Metal on the Mac

Reported 2026-12-29 on the Mac: the Windows Slay the Spire (Steam 646570) stays black in openSU. The user wants OpenGL drawn through
Metal rather than macOS's own OpenGL.

The Mac's Wine runner carries such an OpenGL in `lib/winemetalgl` (geproton-mac plan 9). A 32-bit game always gets it. A 64-bit game
gets it when `WINEDLLPATH_PREPEND` names that folder, and macOS's OpenGL otherwise.

2026-12-30, hidden openSU on the M2: Slay the Spire starts with it, its main menu is drawn right and about 60 frames a second are handed
over. How it looks inside openSU's window is for the user to see; a hidden run cannot show a game's own layer. Installed on the Mac.

2026-12-30, on the Mac: the user dislikes that a 64-bit game needs an entry on a list. Every OpenGL game is to draw through Metal, with no
list and no entry per game.

Done: every plain Wine launch, whatever the store, names the runner's `lib/winemetalgl` in `WINEDLLPATH_PREPEND` when the runner has it.
Slay the Spire checked again that way, hidden, and installed on the Mac.
