---
id: 493
title: openSU fills the graphics memory while the screen is off during a game, until it or Gamescope crashes
status: resolved
symptom: the login session restarts while a game runs with the screen off; the kernel says Not enough memory for command submission, or amdgpu_dm_plane_helper_prepare_fb bind failed, -ENOSPC
state_items: []
tags: [gamescope, sdl, ally, crash, memory]
created: 2026-12-23
updated: 2026-12-25
---

# openSU fills the graphics memory while the screen is off during a game

Seen twice on the ROG Ally on 2026-12-23 while I Am Fish ran with the screen off. At 17:34:48 the session's Gamescope
aborted; at 17:38:41 openSU died inside the graphics driver. Both ended the game and restarted openSU.

## Cause

With the screen off nothing is presented, and SDL's `VULKAN_Submit` frees finished work only on a submission that
presents to a window. `ShellApp::run` still drew each of the game's frames for "the next pass", so every frame kept a
picture of its own: openSU went from 268 MiB to 5.4 GiB in 21 seconds with the screen off, and back to 230 MiB once it
was on. `scratch` has a program that shows the same in SDL alone: 300 draws of 1920x1080 beside a window that is never
presented to hold 2.9 GiB.

What crashed then is whoever asked next:

- Gamescope's `CDRMBackend::Commit` aborted on ENOSPC, as on every commit error but EBUSY and EACCES.
- The driver's `radv_create_cmd_buffer` (Mesa 26.3.2) reads a null pointer when it cleans up after running out.

## Fix

- SDL fork 2efa4763: a submission also frees finished work once 16 submissions wait for it, presented or not.
- `ShellApp::run` takes no game picture while the screen is off; a remote stream's are still taken.
- Gamescope fork 986354f6: a frame that does not fit is dropped and painted again, its modeset kept.

## Shown

On the Ally, 2026-12-24, with openSU 0.7.2-801 and the same game: I Am Fish ran six times with the screen off from its
start to its end, one to five minutes each, where the memory had been full after half a minute. No crash, no restart of
the session, and since the fix no ENOSPC or "Not enough memory" in the kernel's log.
