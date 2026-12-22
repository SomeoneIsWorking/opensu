---
id: 396
title: Libretro cores are labelled built-in, not libretro
status: resolved
symptom: Emulator lists show "mGBA (built-in)" for the libretro core, so a player cannot tell a game can run on libretro
created: 2026-12-22
updated: 2026-12-22
---

# Libretro cores are labelled built-in, not libretro

Reported 2026-12-22 (Fedora): the libretro cores say built-in where they should say libretro, and it was not clear
whether Final Fantasy Adventure (Game Boy, on standalone mGBA) could be played on libretro instead.

It could: `mgba-core` in `assets/emulators.json` covers `gb`, `gbc` and `gba`, and Game settings offered it as mGBA
(built-in). The player, on the game's More page, found no way: only Game settings has the choice, and nothing on the
game's page led there. The game was set to the core through `POST /game/setting`.

## Fix

- The 20 names in `assets/emulators.json` and the interface's texts say libretro.
- A choice kept or sent under an old name still applies (`library::currentEmulatorName`): saved picks are read as the
  new name, and one from an openSU of another version matches.
- A ROM with more than one emulator has an Emulator row on its page, showing the one it runs on, which opens Game
  settings at that choice.

Seen 2026-12-22 on Fedora (0.7.2-465): Settings › Emulators says Libretro and Libretro cores, and the page of Final
Fantasy Adventure has an Emulator row reading mGBA (libretro), its choice saved under the old name.
