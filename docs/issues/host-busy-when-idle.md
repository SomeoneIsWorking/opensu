---
id: 97
title: fedora sounds busy with nothing running
status: resolved
created: 2026-11-26
updated: 2026-12-23
---

# fedora sounds busy with nothing running

Reported by the player (2026-11-25): Fedora sounded busy with heavy CPU use while no agents were
working on it. Reported with a remote play session from fedora to the Ally,
so openSU's host side (capture, encode, the nested Gamescope) is the first suspect.

## Cause and measurement (2026-12-23)

The shell drew Home at every refresh with nothing changing, about 2.5 G instructions a second at
Fedora's 3840x2160, for as long as openSU was open ([189](shell-loop-costs-at-rest.md)), and kept on
with the screen off ([renders-while-screen-off](renders-while-screen-off.md)). Both are fixed.

Over 20 s with openSU idle on Fedora now: the shell takes 0.25% of one core, and the empty game
stage's Gamescope 6% of one.
