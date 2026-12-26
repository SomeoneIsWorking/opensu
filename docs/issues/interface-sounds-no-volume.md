---
id: 578
title: The interface sounds have no volume in the sound settings
status: open
created: 2026-12-26
updated: 2026-12-26
---

# The interface sounds have no volume in the sound settings

Status: open.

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
