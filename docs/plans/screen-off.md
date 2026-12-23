---
id: 434
title: Turn the screen and the stick lights off while everything else runs
status: in-progress
created: 2026-12-23
---

# Screen off

Asked by the user 2026-12-23 for the Ally: while agents work on it, its screen and stick lights should be dark, and
openSU should be able to turn the screen off itself.

## What it does

1. The player picks Screen off: the panel is off (not black, not dim) and the ring lights too, while everything else
   runs. A button, stick, touch or key, or a pad connected from outside, brings both back, and that first press does
   nothing else. The power button still sleeps the machine.
2. Untouched for a time chosen in Settings › Performance (Screen turns off: after 1 to 30 minutes, or never; 10 minutes
   to start with), the same happens by itself, again after each use. Never while a game plays, remote play included.
   This replaces the control-channel command with a renewed idle time that was asked for first: agents get an account of
   their own on the Ally (2026-12-23), so nothing has to call openSU for it.
3. A hidden run never turns the real screen on or off, and input injected by a test does not wake it.

## How it works

`app::ScreenOff` (`src/app/screen_off.hpp`) holds the rules and `session::DisplaySleep` asks Gamescope's own
`gamescope_control.display_sleep`, so its fork needs no change. The stick lights' brightness goes to 0 and back
(`RingLightSettings::setDark`). The control channel has `/screen/off` and `/screen/on`.

## Left

- Seen on the Ally: the panel off by the kernel's own state, back on a button, a stick and a finger, the first press lost.
- The Ally's brightness back to 13107 and its lights to 128, which were set to 0 by hand on 2026-12-23.
