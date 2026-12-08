---
id: 268
title: A game that stops drawing before the stage's stream connects shows black until it draws again
status: open
created: 2026-12-08
updated: 2026-12-08
---

# A game that stops drawing before the stage's stream connects shows black until it draws again

Seen 2026-12-08 on the Ally (found by the prism-pad agent, not the player; Prism's record is its
fork's `docs/issues/0012`): "Prism Launcher (Controller)" launched from Painted Wall showed a black
screen. Prism painted its shelf at 23:21:35.63 and then idled, since it repaints only on input.
Painted Wall logged "shows a window" at 36.032, "Gamescope streams 1920x1080 NV12" at 36.054 and
"Gamescope's stream is streaming" at 36.055, and nothing reached the screen after that. One Right
press on the virtual pad made Prism repaint, and the whole shelf showed at once.

Expected: the stage's current picture shows as soon as its stream starts, whether or not the game
draws again. A game that draws every frame (Minecraft) hides the defect.

Owner to trace: the stage capture, `stream/stage_link_pipewire.cpp`, which shows only frames
Gamescope commits after the stream connects.
