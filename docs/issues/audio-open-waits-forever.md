---
id: 430
title: Opening a sound output can wait forever when PipeWire gives up linking it
status: open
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

Fix at the owner, SDL: the wait has a limit, after which the open fails with an error, as for a stream PipeWire
refuses. Check first that openSU's players open their output again after a refusal.
