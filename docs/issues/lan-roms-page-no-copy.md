---
id: 204
title: ROMs on fedora › Arcade: no way to actually copy the games
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# ROMs on fedora › Arcade: no way to actually copy the games

Reported 2026-12-03 (ROG Ally, 70bb286f), a photo of Settings › LAN › ROMs on fedora › Arcade
(Whole console on, 5 games · 252.0 MB, each game switched on): "How do I actually copy these?"

## Observed

The page lists the console's games with switches, all on, and the hints offer only Turn off and
Add to Quick settings. Nothing says whether they are copied, when, or how to start it.

## Expected

The page shows how far each switched-on game is (copied, copying with progress, waiting), and
switching one on copies it, with a way to start or retry the copy visible on the page.

## Cause

- `src/app/lan_roms.cpp:LanRoms::consolePage` had only switches; Import and the progress rows were
  on the host page one level up (`hostPage`), which the console page does not show.
- `LanRoms::here` matched a game here by title only. An arcade set copied to a device that has not
  named its sets yet is titled by its file there ("mslug5"), so it stayed offered after the copy.

## Fix

- The console page shows Import with what is picked (`importRow`, shared with the host page),
  each game's state in place of its switch while it imports, and a failed one with its reason
  and its switch back.
- A game is here by title or by its file name in that console.
- With nothing left to import, the page shows only Already here.

Shown 2026-12-03 on the Ally: Arcade on fedora, Whole console on, Import 5 games on the page;
the games went Done, 36 %, Queued, then Done, and after a restart all five were Already here.
