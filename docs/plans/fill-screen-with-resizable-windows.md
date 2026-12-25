---
id: 393
title: Resizable game windows are made the size of the screen
status: done
created: 2026-12-22
updated: 2026-12-25
---

# Resizable game windows are made the size of the screen

Asked for 2026-12-22 (Fedora): Little Fighter 2's setup screen looks blurry in openSU, as its window is smaller than
the screen and the picture is stretched. When a window can be resized, openSU should resize it to the screen instead.

## Today
Gamescope scales a smaller window up to its output. The LF2 setup window comes from the shared setup-ui, which opens at
a fixed size and is resizable (`view.cpp`, `ViewOptions::resizable`), so it is a window this would fix.

## Design
- A window that comes to the front, allows resizing and is smaller than the game's screen is given that screen's size.
  The screen is the one the game sees (`GamePresentation::showOn`), so a chosen lower game resolution still holds.
- Resizable means what the window itself says: on X11, size hints whose minimum and maximum differ; for xdg windows, no
  fixed minimum and maximum. A maximum size is never passed.
- Left as they are: fixed-size windows, dialogs, menus, splash screens, tooltips and openSU's own windows. These keep
  being scaled.
- Asked once per window. If the window sets its own size again, openSU does not fight it.
- A per-game switch turns it off, for a game that breaks or lays itself out badly.
- Owner: the Gamescope fork makes the change, as it knows the windows; openSU sets the switch through
  `GamePresentation`. Check Gamescope's own force-fullscreen option before writing a new one.

## To check
- Text size: a window told only its new size may draw at the same pixel size and look tiny on a 4K screen. LF2's setup
  screen must stay readable at couch distance; the window may need the display scale too.
- Games that take the window's size as their render resolution cost more after the resize.

## Done when
LF2's setup screen is sharp and readable in openSU on Fedora, and a fixed-size window still shows as before.

2026-12-23: the first build reached Wayland windows only; X11 ones, a Wine game's and SDL's among them, are
now resized too (Gamescope fork 08effd41), also when SDL marks them transient for the root. In a hidden run a
resizable 640x360 X11 window became 1280x800 and a fixed one stayed 640x360. Left is one look: LF2's setup
screen in openSU on Fedora, sharp and readable from the couch.

2026-12-25, a hidden run on a 3840x2160 screen: the setup screen was sharp and a fifth of the screen wide, too small to read
from the couch, as feared above. A game now starts with the scale openSU itself draws at on that screen
(`GamePresentation::launchEnvironment`, `SDL_VIDEO_X11_SCALING_FACTOR`), smaller in step with a lower game resolution
and left out where windows keep their size. The same screen then reads well and fills two fifths of the width. SDL 3
programs take it; a setup window of another toolkit is made the screen's size at its own scale. Done.
