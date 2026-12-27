---
id: 593
title: openSU freezes for good when the page of a game with settings of its own opens
status: investigating
symptom: The Ally's home screen stopped answering touch and pad after leaving a remote game (2026-12-27)
created: 2026-12-27
updated: 2026-12-27
---

Told by the user on 2026-12-27: the home screen on the Ally took neither touch nor controller.

The main thread was inside `gpu2d::Text::shape` for good, on the label "1 changed: " and 16 bytes of garbage. Two causes:

- `LayeredSettings::changed` walked rows whose `ScopedValue::setting` pointed into a schema already destroyed
  (since ab41c1c1a, 2026-12-02), so a changed setting's name was read from freed memory.
- `gpu2d::Text::shape` never got past a zero byte, on which `SDL_StepUTF8` does not advance (since gpu2d 31bb49c,
  2026-12-23). Before that the same garbage was only drawn.

Fix: the schema outlives its rows, and `rows` and `scopedValues` refuse a temporary one at compile time; gpu2d 9a319db
steps over a zero byte. Tests: `emulator_flow` (`aGamesChangedSettingsAreNamed`), gpu2d `text` (`zeroByteIsSteppedOver`,
which hangs without the fix). Installed on the Ally (rebooted, home screen drawing) and on
Fedora as 0.7.2-1045 on 2026-12-27. Left: the page of a game with changed settings opened on the Ally.
