---
id: 656
title: An OpenGL game can draw through Metal on the Mac
status: open
symptom: Slay the Spire's Windows version shows a black screen on the Mac
state_items: []
tags: [wine, launch, mac, game-fixes, opengl]
created: 2026-12-30
updated: 2026-12-30
---

# An OpenGL game can draw through Metal on the Mac

Reported 2026-12-29 on the Mac: the Windows Slay the Spire (Steam 646570) stays black in openSU. The user wants OpenGL drawn through
Metal rather than macOS's own OpenGL.

The Mac's Wine runner carries such an OpenGL in `lib/winemetalgl` (geproton-mac plan 9). A 32-bit game always gets it. A 64-bit game
gets it when `WINEDLLPATH_PREPEND` names that folder, and macOS's OpenGL otherwise.

Wanted: openSU picks it for the games listed with `"opengl": "metal"` in `assets/compatibility.json`, under a runner that has the
folder. Slay the Spire is the first.

Still to come: a choice for the player on a game's page, for a game the list lacks.
