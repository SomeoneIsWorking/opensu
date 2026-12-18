---
id: 340
title: The Ally never dims or sleeps when idle in openSU's session
status: resolved
symptom: the Ally left idle in openSU's session keeps its screen on and never sleeps
state_items: []
tags: [session, power, ally]
created: 2026-12-17
updated: 2026-12-18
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

## Fix

`host::IdleSleep` (`src/host/idle_sleep.*`) is that owner, made only in openSU's own session
(`HostServices::detect` with `--session`). With no openSU input for five minutes it dims the
backlight to a third and the shell's loop rests. Ten minutes later it suspends through logind. A
game, remote play or a launch holds both off, and hosting games for other devices holds off only
the suspend. Input or a wake (CLOCK_BOOTTIME pulling ahead of CLOCK_MONOTONIC) brightens the screen
again. `POST /idle` shortens the delays for a test.

## Proof

On the Ally, 2026-12-18, openSU's session on this change: with `/idle` set to `{"dim":20,"sleep":3600}`
the backlight went from 45875 to 15073 of 65535 ("the player is away: the screen dims from 70%"),
and a key through `/key` brought it back to 45875 ("the player is back"). The suspend step is
covered by `idle_sleep_test` only: suspending the Ally from a test leaves it with nobody to wake it.
