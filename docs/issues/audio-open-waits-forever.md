---
id: 430
title: Opening a sound output can wait forever when PipeWire gives up linking it
status: resolved
symptom: openSU would freeze while it opens its sound, the hotplug thread idle; seen only in a stress program
state_items: []
tags: [audio, sdl, linux]
created: 2026-12-23
updated: 2026-12-23
---

Found 2026-12-23 proving 428, never seen in openSU: with the default output switched every few milliseconds, the
fixed SDL stopped after 2881, 25455 and 25748 opens.

Cause, from the stacks: `PIPEWIRE_OpenDevice` waits in `pw_thread_loop_wait` until its stream is linked or fails, with
no limit. WirePlumber logs `link failed` for a link the switch interrupted and does not try again, so the stream gets
neither.

Fix, in the SDL fork (62b36bbbe): the wait ends after five seconds and the open fails with an error, as for a stream
PipeWire refuses. openSU never opened a refused output again until it next rested, so its sounds stayed silent:
`SdlSoundPlayer::follow` now tries it again on a new output name, else after 5 s, doubling to five minutes, and
`live` tries it before a remote game's sound.

Shown on a private PipeWire with no session manager, where no stream is ever linked: the SDL before it was still
waiting when killed after 15 s, the fixed one refused after 5003 ms; 1200 opens with the default switching all opened.
The retry is shown by `sdl_sound_player_test`, not in a running openSU.
