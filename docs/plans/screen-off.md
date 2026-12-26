---
id: 434
title: Turn the screen and the stick lights off while everything else runs
status: done
created: 2026-12-23
---

# Screen off

Asked by the user 2026-12-23 for the Ally: while agents work on it, its screen and stick lights should be dark, and
openSU should be able to turn the screen off itself.

## What it does

1. The player picks Screen off: the panel is off (not black, not dim) and the ring lights too, while everything else
   runs. A button, stick, touch or key, or a pad connected from outside, brings both back, and that first press does
   nothing else. So does the power button in the dark (user, 2026-12-26); with the screen on it sleeps the machine.
2. Untouched for a time chosen in Settings › Performance (Screen turns off: after 1 to 30 minutes, or never; 10 minutes
   to start with), the same happens by itself, again after each use. Never while a game plays, remote play included.
   This replaces the control-channel command with a renewed idle time that was asked for first: agents get an account of
   their own on the Ally (2026-12-23), so nothing has to call openSU for it.
3. A hidden run never turns the real screen on or off, and input injected by a test does not wake it.

## How it works

`app::ScreenOff` (`src/app/screen_off.hpp`) holds the rules and `session::DisplaySleep` asks Gamescope's own
`gamescope_control.display_sleep`, so its fork needs no change. The stick lights' brightness goes to 0 and back
(`RingLightSettings::setDark`). While the screen is off, and until a second after the hand that lit it let go,
`host::LogindBlock` holds logind's `handle-power-key`, so a press only wakes (issue 576). The control channel has `/screen/off` and `/screen/on`.

## Shown

On the Ally with 0.7.2-616, 2026-12-23, by the kernel's own state (`/sys/class/drm/card1-eDP-1`): `/screen/off`, and a
minute untouched, turn the output off (`dpms` Off, `enabled` disabled) and the lights to 0. A key, a pad connecting, a
d-pad, a stick and a finger, each from a device made through uinput, bring both back; the first press moved nothing, the
second did. `/input` leaves it dark. The brightness is the player's own 61 %: the 13107 first noted was openSU's dimmed
level.

Not shown: the machine waking from sleep with the screen off, which only the tests cover (issue 436).
