---
id: 433
title: A game started in a hidden run is heard, and can rumble a real pad
status: resolved
symptom: agents' hidden runs on the Ally at night play sound and could vibrate its built-in pad
state_items: [S003, S012]
tags: [hidden, sound, gamepad]
created: 2026-12-23
updated: 2026-12-23
---

# Hidden runs' games reach the speakers and the real pads

2026-12-23, the Ally at night: hidden runs of openSU started two games there, with sound.

Causes:
- Sound: `ShellApp::launch` left a hidden run's game to the run's environment, and with none set it played on the
  machine's output.
- Rumble: openSU reads no real pad in a hidden run, but the game does. `EvdevPads` tells it to ignore every pad but the
  virtual one's id, chosen among those no pad it reads has. It reads none there, so it chose the Xbox 360 id, which
  the Ally's own pad has too (the pad service shows it under that id).

Fix:
- `HiddenGameSound`: without `--sound` or a sink named in its environment, a hidden run's games play into a sink of the
  run's own, and streams that ignore it are moved there about once a second; without PipeWire they open no device. A
  game the Steam client starts has the client's environment, so such a run refuses it.
- `foreignUsbIds`: a hidden run counts the ids of all the system's input devices as taken, and with none left shows the
  game no pad. A pad connected after the run began is not counted.
- Not covered: Windows and macOS, where games read the pads themselves.

Shown 2026-12-23 on the desktop with two stand-in games beside an output of a real device's priority: both played only
into the run's own sink, the default output did not change and the sink went with the run. One that ignores its
environment played on the default output for about 0.1 s first. The pad ids are shown by the tests alone; agents'
runs on the Ally have an account without sound and pads since that day.
