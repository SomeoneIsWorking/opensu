---
id: 505
title: openSU hangs while it quits when the default speaker changes at that moment
status: resolved
symptom: openSU is told to quit, its window goes and the process stays for good; the session does not start again
state_items: []
tags: [audio, sdl, quit, ally]
created: 2026-12-23
updated: 2026-12-24
---

# openSU hangs while it quits when the default speaker changes at that moment

Seen on the Ally on 2026-12-23 with 0.7.2-742: `/quit` was taken at 21:01:18, and three minutes later the process was
still there, in `SdlSoundPlayer`'s destructor, with SDL's hotplug and playback threads waiting as well.

## Cause

`SDL_audio.c:SDL_UnbindAudioStreams` in SDL reads which physical device a stream's logical device is on once to lock it
and again to unlock it. PipeWire named another default speaker in between, so the old device stayed locked for good and
the new one was unlocked by a thread that did not hold it. SDL's own main branch has the same code (2026-12-23).

## Fix

In the SDL fork the device is taken through `ObtainLogicalAudioDevice`, which checks that it locked the one the logical
device ended up on. A silent program that changes the default speaker while it opens, binds and destroys streams hung
within 158 rounds in three runs of three before, and in none of three after (216 rounds each).

Quit on the Ally with the fix (0.7.2-779, told to quit for an update, 2026-12-24): it ended and the next openSU ran half a
second later.
