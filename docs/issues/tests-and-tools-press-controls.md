---
id: 645
title: Tests and tools press controls the player's machine can see
status: resolved
symptom: a test's virtual pad is a controller to every program on the machine; one of another project's started a game on the player's desktop on 2026-12-29, and a tool here pressed Enter there the same evening
state_items: []
tags: [tests, tools, input]
created: 2026-12-30
updated: 2026-12-30
---

The rule since 2026-12-30: no simulated input that can reach another program, so no virtual pad or `uinput` device and no key, mouse or
touch events sent to the desktop. Input that stays inside the product is fine, its control channel's press commands above all (made clear
the same day; a first reading banned every press). The product's own virtual pads for streamed and mapped games stay.

## Gone

- Tests that made a kernel input device: `pads_test`, `evdev_resync_test`, `remote_pad_test`, `virtual_pad_motion_test`, and the
  kernel's part of `virtual_dualshock4_test`, `pad_rumble_test` and `wireless_xbox_test`, whose parts on plain values stay. Records
  that name them say what was tested then. Reading a pad, a mapped chord on the virtual pad, a Joy-Con pair and rumble through the
  kernel now have only the player's own use as their check.
- `tools.game_run --pad`, the pad it made, and the mark that kept openSU off such a pad (`leftAlonePhys`).
- The `key` and `click` steps of `tools/frame_cost`, which pressed on the player's own screen, with the I Am Fish spot that walked its menus.
- The presses in `tools/file_requests`, which goes through `/files/request` and `/screen/pick`.

## Kept

- `tools/vm` presses inside its virtual machine, `tools/framegen_quality` through its runner's own control channel, and `tools/nat_lab`,
  `tools/screenshots` and `tools/trailer` through a hidden openSU's.
- `tools.game_run --key` presses on the headless Gamescope the run started, and refuses when that screen has the desktop's name.

## By hand only

An openSU that hosts a stream makes a virtual pad for its guest (`gamepad::RemotePad`), hidden runs included, and the whole machine sees
it. Trying that is allowed since 2026-12-30 as a one-off by hand when a change needs it, never in a standard run:

- `lan-busy`, `lan-question` and `online-stream` of `tools/nat_lab`, which `all` leaves out (`cases.HOSTING`), the remote shot of `tools/trailer`
  (`--guest`), and the file chooser of a streamed game.
- The player's own openSU skips pads that carry openSU's mark (`VirtualPad::isOwn`). Other programs do not, Steam and a running game above
  all, so such a try waits until neither runs.
