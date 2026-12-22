---
id: 390
title: Joy-Con X and Y come out swapped on the Xbox-layout pad
status: open
created: 2026-12-21
updated: 2026-12-22
---

# Joy-Con X and Y come out swapped on the Xbox-layout pad

Reported 2026-12-21 (device not named): on the Xbox-layout virtual pad a Joy-Con's X and Y are
the wrong way round; A and B are right.

Cause: `EvdevDevice` (`src/gamepad/evdev_device.cpp`) marked only Sony pads as reporting their
face buttons by position. hid-nintendo also reports them by position (X, the top button, as
BTN_NORTH; Y, the left one, as BTN_WEST), so the translator read them in xpad's order (BTN_X west)
and swapped them. The same held for the Switch Pro Controller and the Wii U Pro Controller. Wii
remote parts are unaffected: `WiiRemoteLayout` already emits xpad's order.

Fix: Nintendo's vendor id counts as positional too. Code 9d173ff4e, 2026-12-21.

Left to show: a Joy-Con pair (or a Switch Pro Controller) connected, Devices › Controllers › its
check screen open: pressing the top button (Nintendo's X) lights the top one, the left button
(Nintendo's Y) the left one; then the same two in a game.
