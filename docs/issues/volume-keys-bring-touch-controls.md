---
id: 671
title: The volume buttons bring up the touch controls, and a streamed game has no setting to turn them off
status: resolved
symptom: On the ROG Ally the volume buttons make the on-screen touch controls appear; no setting for them can be found.
state_items: []
tags: [input, touch, remote-play, ally]
created: 2026-12-31
updated: 2026-12-31
---

# The volume buttons bring up the touch controls, and a streamed game has no setting to turn them off

Reported by the user 2026-12-31 on the ROG Ally, streaming a game from the PC.

**Cause.**

1. `ShortcutRouter::fromKeys` counts the volume keys as a keyboard in use (`LastDevice::noteKey`), and over a streamed game Dynamic
   showed the touch controls for anything but a controller (`settings::touchWanted`), a keyboard included.
2. `LayeredSettings::schemaOf` declares Touch controls, their layout and size only for games of the built-in runners, although
   `ShellApp` reads them for a streamed game too.

**Fix.** A volume key is heard apart from the others (`Keys::volume`, `LastDevice::noteVolume`): the player counts as present, and the
latest device stays what it was. Dynamic shows the controls only while a finger gave the latest input, so a keyboard or mouse hides
them too. `settings::declareTouch` holds Touch controls, their layout and size, and a streamed game's own Game settings and
Settings › Network › Streaming › Every game list them.
