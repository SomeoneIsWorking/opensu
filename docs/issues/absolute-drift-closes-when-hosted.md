---
id: 313
title: Absolute Drift closes at once when hosted for a guest
status: open
symptom: the Ally asked Fedora to stream Absolute Drift (GOG, native Linux); the game ended 0.8 s after gogdl started, before it showed a window, and remote play ended with it
state_items: []
tags: [remote, gog, launch]
created: 2026-12-15
updated: 2026-12-15
---

# Absolute Drift closes at once when hosted for a guest

Seen 2026-12-15 20:00Z (Fedora host, build/agent at 0400f9b4 plus the 226 capture work, the Ally as
guest): `/game/launch lan:<fedora>:gog:1136126792` on the Ally started it on Fedora inside the
session's Gamescope (`gogdl launch ".../Absolute Drift" 1136126792 --platform linux` at
20:00:01.628Z); at 20:00:02.440Z the host logged "Absolute Drift is over: Absolute Drift closed
before it showed a window", ending remote play. The user journal has nothing from the game itself.

The same game ran in openSU's nested Gamescope on Fedora for the frame generation work
(`adaptive-lsfg-vk.md`), so what differs is the hosted launch: the remote sink in
`PIPEWIRE_NODE`/`PULSE_SINK`, the 1920 x 1080 screen the guest asked for, or gogdl's own exit.

Next: run the hosted launch once with the game's own output kept (gogdl's and Unity's
`Player.log`) to see who ended it.
