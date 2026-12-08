---
id: 185
title: Another Painted Wall's PS2 game is marked "PC"
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# Another Painted Wall's PS2 game is marked "PC"

Reported 2026-12-03 (ROG Ally): Ben 10 also shows PC, and what PC means is unclear

Status: fixed 2026-12-03. The listing carries the default emulator's catalog id (`runnerId`), and
`artwork/artwork_store.cpp:giveStored` gives another Painted Wall's game the icon this device keeps
for that emulator (`runnerIdOf`), as it does its own games. On the Ally, Fedora's Ben 10 shows
PCSX2's own icon (the user's picture of it, 2026-12-03, matches) beside the stream icon.

- Fedora's Ben 10 - Protector of Earth (PS2, PCSX2 there) carries "PC" on the Ally: the first
  capitals of "PCSX2", shown because no picture of the emulator is given to another Painted Wall's
  game.
- The Ally keeps PCSX2's own icon (`artwork/runners/pcsx2.png`), which its own PS2 games show.
