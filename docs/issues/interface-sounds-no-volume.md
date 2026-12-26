---
id: 578
title: The interface sounds have no volume in the sound settings
status: resolved
created: 2026-12-26
updated: 2026-12-26
---

# The interface sounds have no volume in the sound settings

Status: fixed (2026-12-26).

Reported by the player (2026-12-26, ROG Ally): when the interface sounds were silent
(`interface-sounds-stay-muted.md`), the sound settings had neither a volume nor a mute for them, so
nothing there explained the silence or could undo it.

## Found

Settings › Audio has a switch, UI sounds (`Settings::uiSounds`), a choice of the set, Interface
sounds, and Menu music, which also needs that switch. None is a volume, "UI sounds" and "Interface
sounds" do not read as one thing, and Devices › Audio has none of them and does not point to them.

## Decided

- The switch becomes a volume from 0 to 100 %, where 0 is off. A switch turned off before is read as 0.
- Its home is Settings › Audio; Devices › Audio gets a row that opens it.
- Menu music follows it, as it followed the switch. Games and the system's volume do not.
- It applies at once, and each step plays a sound at the new volume.

## Built

`Settings::interfaceVolume`, read by `audio::SdlSoundPlayer::setVolume` as a gain on each effect's
stream and by `MenuMusic` on its loop. Settings › Audio starts with Interface sounds volume, over the
set and Menu music, with the system's Volume and Mute under a heading of their own; at 0 its note
says it is off. Devices › Audio has Interface sounds, which opens that page.

Tests: `sdl_sound_player_test` (nothing plays at 0, the lowest step plays), `settings_test` (the old
switch off reads as 0), `settings_controller_test`, `devices_controller_test`. A hidden run shows the
page.
