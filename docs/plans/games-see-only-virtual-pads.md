# Games see only the virtual pads

The player, 2026-12-06 (Fedora desktop), on hearing that a game started outside Painted Wall on the
ROG Ally reads InputPlumber's pad directly, so Vibration strength cannot reach it there:

- "IMO games should only see the virtual pad"
- "Well if we make the Distro then I don't plan on installing Steam or InputPlumber there anyway"

## Design

- Whenever Painted Wall runs, every game reads Painted Wall's virtual pads and never a real pad:
  the games it launches (as now) and any other program with the focus. The real pads are Painted
  Wall's alone: grabbed, so their evdev and joystick nodes carry nothing to anyone else.
- The shell in front reads the real pads and the virtual pads rest; another window in front gets
  the virtual pads live, with no game mapping; a game Painted Wall launched gets them with its
  mapping, as now. The virtual pads stay while focus moves, so no program sees a pad come and go.
- Everything that passes through the virtual pads (Vibration strength, the motors, the mappings,
  chords, gyro through the DualShock 4) then holds for every game, wherever it was started.
- In the distro ([ideas](../ideas.md)) there is no Steam and no InputPlumber: Painted Wall reads the
  handheld's own pad nodes itself.

## Open

- Outside Gamescope (the KDE desktop) Painted Wall has no focus source today
  (`app::FocusFollow`: "without a source Painted Wall always holds the focus"), so it cannot tell
  its own window in front from another; this needs one (KWin's active window).
- A grab does not hide a pad's hidraw node, which SDL's HIDAPI drivers and Steam read directly
  (Sony and Nintendo pads); hiding those takes a node permission only root sets (a udev rule from
  the root helper, or the distro's own rules).
- On the current machines the desktop's Steam and InputPlumber would see only the virtual pads too
  (Steam Input's per-controller configs, the Ally's back buttons through InputPlumber).

## State

- Games Painted Wall launches already see only the virtual pads (`gamepad::PadSource::hold`, SDL
  told to ignore every other controller). Nothing else is built.
