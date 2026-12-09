---
id: 270
title: An idle shell on its home screen keeps a quarter of a core busy
status: open
created: 2026-12-09
updated: 2026-12-09
---

# An idle shell on its home screen keeps a quarter of a core busy

Seen 2026-12-09 on Fedora (found by the fedora agent, not the player): the installed Painted Wall,
started by this agent at 16:44 the day before and left on the home screen with no game and no
input, averaged 29.5% of a core over 8.4 hours. `top -H` over 3 s put 23.6% on the main thread;
the audio thread was 0.3% and the stage's headless Gamescope (3840x2160 at 60 Hz) 2.3%.

Expected: a shell nobody uses does next to no work; the home screen redraws only when something on
it changes.

Not traced yet. Next: count the main loop's passes and draws per second while idle with the
shell's own perf lines (`perf-units`), then find what keeps it drawing.
