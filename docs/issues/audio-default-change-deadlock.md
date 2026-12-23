---
id: 428
title: openSU freezes when the default sound output changes while it opens its own
status: resolved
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

Fix, in the SDL fork (0ba6948a0): `PIPEWIRE_OpenDevice` took the loop's lock only to read the list of outputs, so
that list has a lock of its own, never held while another is taken. SDL's own fix of 2026-12-14 (064723062d) does not
cover this. Proposing it upstream needs the user's go.

Shown 2026-12-23 with a stress program on a private PipeWire and WirePlumber: two outputs, the default switched
between them without pause while the program opens and closes devices. The former SDL froze after 7, 126 and 954
opens, its stacks those above; the fixed one opened 25455 and 25748 devices, and what stopped it then is another
wait, 430.

A systemd restart does not end the frozen process within 50 s; it had to be killed.
