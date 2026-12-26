---
id: 576
title: With the screen off, the power button wakes the screen and then puts the machine to sleep
status: resolved
symptom: a press of the power button in the dark shows the screen for a moment and the Ally sleeps
state_items: []
tags: [session, screens, ally]
created: 2026-12-26
updated: 2026-12-26
---

# The power button sleeps a machine whose screen is off

Reported 2026-12-26 on the ROG Ally with openSU OS: when the screen is off, a press of the power button should only wake
the screen. It wakes the screen and the machine then goes to sleep. This replaces plan 434's rule that the power button
sleeps the machine with the screen off too.

Seen in the Ally's logs of that day (0.7.2-974-g027c7b17), 14:21:16: openSU logs `the screen is on`, and in the same
second logind logs `Power key pressed short` and `Suspending...`.

Cause: one press has two readers. Gamescope hands the key to openSU, whose `ScreenOff::follow` lights the screen, and
logind reads the same button from its device and, by openSU OS's `HandlePowerKey=suspend`, puts the machine to sleep.
Nothing told logind that the press was only for the screen.

Fix: while the screen is off openSU holds logind's `handle-power-key` lock (`host::LogindBlock`, taken by
`ShellApp::followScreenOff` as `ScreenOff::takesPowerButton` says), which logind respects whatever
`PowerKeyIgnoreInhibited` says. logind reads the press by itself, before openSU or after it, so the lock stays until a
second after the hand that lit the screen let go. With the screen on, on the desktop, at the login screen and when
openSU ends there is no lock and the button is the system's as before. No change in openSU OS is needed.

`screen_off_test` covers a press held long, one that comes up in the same pass, and a second press after the wake.

Shown on the Ally 2026-12-26 with 0.7.2-991-g328835c1b, `KEY_POWER` pressed on a keyboard made through uinput, which
logind watches as it does the real button, and `systemd-suspend.service` run as `true` for the test:

- in the dark, a short press and one held five seconds: logind logs `Power key pressed short` and nothing more, openSU
  lights the screen, and the lock goes a second after the button came up;
- with the screen on, the next press: `Suspending...` in the same millisecond, as before.

Not shown: the real button, and a press over a game the player picked the dark for. Games run on openSU's own stage, so
its window has the keyboard there too; where the stage could not start, the press reaches the game and a pad has to
light the screen.
