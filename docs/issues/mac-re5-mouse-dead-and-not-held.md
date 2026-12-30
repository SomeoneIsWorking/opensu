---
id: 658
title: Resident Evil 5 on the Mac gets no mouse, and the pointer is not held
status: open
symptom: clicks work in Resident Evil 5 but moving the mouse does not turn the camera or aim, and the pointer leaves the game
state_items: [S066]
tags: [wine, mac, embed, mouse]
created: 2026-12-30
updated: 2026-12-30
---

# Resident Evil 5 on the Mac gets no mouse, and the pointer is not held

Reported 2026-12-30 on the Mac, playing Resident Evil 5 in openSU: the mouse does nothing in the game, and openSU does not lock the
pointer to it either.

Narrowed the same day: clicks reach the game; what is missing is the movement for camera and aiming.

Cause: with a mouse connected, `macdrv_gcmouse_input_active` made winemac take raw motion only from macOS's GameController, which gives
a hosted game none, so everything read through raw input or DirectInput moved by zero. Clicks came another way. `tests/embed/client.py
--capture` of geproton-mac shows it: 0,0 before, the motion sent after. From Wine f275519 openSU's `relative` is the raw motion, and the
game reports whether it holds or confines the pointer, which `LayerHostOverlay` then does with the Mac's.

Open until it has been seen in play.
