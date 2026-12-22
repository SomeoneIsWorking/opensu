---
id: 428
title: openSU freezes when the default sound output changes while it opens its own
status: open
symptom: The window stops drawing and is marked "Not Responding"; a controller does nothing. The control channel still answers with the last state.
state_items: []
tags: [audio, sdl, linux]
created: 2026-12-23
updated: 2026-12-23
---

Reported 2026-12-23 on Fedora (0.7.2-549): streaming the desktop to a television with Moonlight, the controller
moved nothing in openSU. Its buttons reached the PC; openSU had stopped drawing.

Cause, from the stacks of the frozen process: two locks taken in opposite order in SDL's PipeWire backend.

- Main thread: `SDL_OpenAudioDevice` holds the device's lock, and `PIPEWIRE_OpenDevice` waits in
  `pw_thread_loop_lock`.
- `SDLPwAudioPlug` thread: runs inside that loop, so it holds its lock; `metadata_property` reports the new default
  output, and `SDL_DefaultAudioDeviceChanged` waits in `ObtainPhysicalAudioDevice` for the device's lock.

Sunshine makes its own output the default at each stream start and gives the old one back at its end. A headset
or a television plugged in at the wrong moment can do the same.

Fix at the owner, SDL: hand the default change to a thread without the loop's lock, as SDL's other device changes
are. Check first whether a newer SDL has it. Proposing it upstream needs the user's go.

A systemd restart does not end the frozen process within 50 s; it had to be killed.
