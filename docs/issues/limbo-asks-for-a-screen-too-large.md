---
id: 539
title: LIMBO closes at its start on the tablet
status: resolved
symptom: LIMBO on the MatePad ends in Wine's crash dialog; DXVK logs "Setting display mode 7200x4050"
state_items: []
tags: [android, wine, display]
created: 2026-12-25
updated: 2026-12-25
---

Found on the tablet on 2026-12-25 with Wine for Android 11.22-3. `WineActivity.create_desktop_view` gave Wine the
tablet's density, 360 dpi, while the 1920x1080 desktop is already stretched to the screen. Two Wine changes of 2026-12-16
ran the desktop's mode at 96 dpi whenever its size was not the panel's, so a DPI-aware game saw its screen 3.75 times too
large and asked for that as its mode.

Fix: a desktop of its own size runs at 100% scale (`desktop_dpi` in Wine's activity, 96 in `WindowsGameActivity`), and the
two Wine changes are gone. `tests/desktop-scale` in wine-android compares the screen with the mode for every awareness.

Shown on the tablet the same day: the test program sees the mode's size in all six cases (7200x4050 and 3000x2250 before),
LIMBO reaches its title and stays there, and Zuma's Revenge fills the screen in Hi-Res.

Published in Wine for Android 11.22-3 on 2026-12-25.
