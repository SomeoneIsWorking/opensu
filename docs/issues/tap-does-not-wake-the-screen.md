---
id: 501
title: A tap does not wake the Ally's screen when only the screen is off
status: wontfix
symptom: the Ally runs with its screen off; a finger on the screen leaves it dark
tags: [ally, screen, touch]
created: 2026-12-23
updated: 2026-12-23
---

# A tap does not wake the Ally's screen when only the screen is off

Reported 2026-12-23 on the Ally: with only the screen asleep and the machine awake, tapping it does nothing.
Plan 434 says a finger wakes it, but that was shown with a finger made through uinput, not on the real panel.

## Cause (2026-12-23)

The user tapped the dark screen on 2026-12-23 while the touch controller's interrupts were logged: none came. The panel
senses nothing while it is off, so no program can see the tap.

The user settled for buttons: any button lights a dark screen. The controls are read apart from the screen, so a dark
one does not switch them off, and `ScreenOff` already lights it on any pad button, key or touch. Moving the picture
between the TV and the handheld gets a chord (plan 502).
