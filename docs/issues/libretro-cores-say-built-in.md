---
id: 396
title: Libretro cores are labelled built-in, not libretro
status: open
symptom: Emulator lists show "mGBA (built-in)" for the libretro core, so a player cannot tell a game can run on libretro
created: 2026-12-22
updated: 2026-12-22
---

# Libretro cores are labelled built-in, not libretro

Reported 2026-12-22 (Fedora): the libretro cores say built-in where they should say libretro, and it was not clear
whether Final Fantasy Adventure (Game Boy, on standalone mGBA) could be played on libretro instead.

It can: `mgba-core` in `assets/emulators.json` covers `gb`, `gbc` and `gba`, and the game's settings offer it as mGBA
(built-in).

## To do

- The 20 names in `assets/emulators.json` end in "(libretro)", as do the guides that name them.
- The names are also the saved choice (`settings/game_settings_store`, `emulatorKey`), so a kept "... (built-in)" must
  read as the new name, or better, the choice is kept by the entry's `id`. The name also reaches other openSUs over LAN
  (`lan/wire.hpp`), where an older one still sends the old one.
