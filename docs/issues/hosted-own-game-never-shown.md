---
id: 300
title: A hosted own game's window is never recognized, so its stream is held black
status: investigating
created: 2026-12-15
updated: 2026-12-15
---

# A hosted own game's window is never recognized, so its stream is held black

Found 2026-12-15 (Fedora) while proving guest scaling ([284](fsr-sharpness-not-found.md)).

## Reproduce

A hidden host openSU inside a 640x360 headless Gamescope, an own game that runs
`ffplay -fs` on a still (SDL's X11 driver, on Gamescope's Xwayland), a hidden guest paired with it
launching the game (`scratch/fsr/filters.py`).

- Observed: the host's launch never logs `is running` or `shows a window`; its `/state` stays at
  `launching: true`, `inGame: false`. `RemotePlay` holds the hosted video until the game shows
  (`held = forGuest && !shown_`, `shown` being `LaunchMailbox::gameRunning`), so the host never
  opens an encoder and the guest gets no video packet (`codec=none decoded=0`) the whole minute.
- Expected: the game's window is recognized within a second of mapping, and the guest sees it.
