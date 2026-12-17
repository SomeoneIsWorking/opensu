---
id: 340
title: The Ally never dims or sleeps when idle in openSU's session
status: open
symptom: the Ally left idle in openSU's session keeps its screen on and never sleeps
state_items: []
tags: [session, power, ally]
created: 2026-12-17
updated: 2026-12-17
---

# The Ally never dims or sleeps when idle in openSU's session

The player, 2026-12-17, on the Ally: after time outside, the Ally was still showing its screen. It
had not dimmed or slept.

openSU leaves idle dimming and sleep to the system (`ShellWindow::keepScreenOn`, "dims and the
machine sleeps as the system says"). On the desktop, Plasma's power management does that. In
openSU's own session (`opensu --session` under Gamescope), nothing does: logind reports
`IdleHint=no` and no idle action is set, and no sleep blocker was held. To fix at the owner:
openSU's session needs an idle owner that dims the screen and then sleeps, and holds off while a
game plays or remote play hosts.
