---
id: 576
title: With the screen off, the power button wakes the screen and then puts the machine to sleep
status: open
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
