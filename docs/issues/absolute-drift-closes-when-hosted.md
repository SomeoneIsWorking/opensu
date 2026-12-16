---
id: 313
title: Absolute Drift closes at once when hosted for a guest
status: resolved
symptom: the Ally asked Fedora to stream Absolute Drift (GOG, native Linux); the game ended 0.8 s after gogdl started, before it showed a window, and remote play ended with it
state_items: []
tags: [remote, gog, launch]
created: 2026-12-15
updated: 2026-12-16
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

## Cause (2026-12-16, Fedora)

Not hosting: a local launch of the same game on Fedora (openSU 0.7.2-177 in a headless Gamescope)
ended the same way in 0.8 s. The game's scope logged gogdl's own traceback,
`ModuleNotFoundError: No module named 'gogdl'`. gogdl's uv tool environment
(`~/.local/share/uv/tools/gogdl`) was built on Python 3.14; Fedora's Python is now 3.15, so its
`python` finds none of the packages installed under `lib/python3.14`. openSU took gogdl's command
line, which names the game's folder, for the game (the hint matched), then saw it end.

Fixed on this machine by installing gogdl again as `docs/guide/stores.md` says (`uv tool install
--reinstall` at the pinned revision; `gogdl --version` reads 1.3.1). A program that fails before the window is now named by its status ("closed before it showed a
window (its program ended with status 3)" in `handoff_test`), so a broken launcher reads
differently from a game that quit.

Shown after the reinstall: locally "Absolute Drift shows a window" 3 s after gogdl started; hosted,
the Ally's `/game/launch lan:<fedora>:gog:1136126792` brought the game up on Fedora ("shows a
window" at 2 s) and the Ally showed its title screen streamed at 60 fps.
