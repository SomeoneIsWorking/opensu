---
id: 645
title: Tests and tools press controls the player's machine can see
status: open
symptom: a test's virtual pad is a controller to every program on the machine; one of another project's started a game on the player's desktop on 2026-12-29, and a tool here pressed Enter there the same evening
state_items: []
tags: [tests, tools, input]
created: 2026-12-30
updated: 2026-12-30
---

The rule since 2026-12-30: no test, check or tool simulates a press, a touch or a pointer move. The product's own virtual pads for
streamed and mapped games stay.

## Gone

- Tests that made a kernel input device: `pads_test`, `evdev_resync_test`, `remote_pad_test`, `virtual_pad_motion_test`, and the
  kernel's part of `virtual_dualshock4_test`, `pad_rumble_test` and `wireless_xbox_test`, whose parts on plain values stay. Records
  that name them say what was tested then. Reading a pad, a mapped chord on the virtual pad, a Joy-Con pair and rumble through the
  kernel now have only the player's own use as their check.
- `tools.game_run --key` and `--pad`, the pad they made, and the mark that kept openSU off such a pad (`leftAlonePhys`).
- `HiddenShell.press_in_game`, and the `key` and `click` steps of `tools/frame_cost` with the I Am Fish spot that walked its menus.
- The presses in `tools/file_requests`, which goes through `/files/request` and `/screen/pick`.
- The press, key, text and click commands of `tools/vm`, and the presses of `tools/framegen_quality`, whose scenes are now what a game shows
  by itself. One key stays: a Windows installer in its virtual machine waits for it before it starts.

## Left

These send presses to a hidden openSU's own control channel (`/input`, `/key`, `/text`), which nothing else on the machine sees. They
are not run until they go through commands, or are deleted: `tools/nat_lab`, `tools/screenshots` and `tools/trailer`. The polkit walk in `docs/guide/environment.md` is written as presses and needs a command for its question.

An openSU that hosts a stream makes a virtual pad for its guest (`gamepad::RemotePad`), hidden runs included, and nothing keeps that pad
from the rest of the machine. So no tool hosts a stream either: the streams of `tools/screenshots` and `tools/trailer` go or change with
the rest. Remote play is checked by its tests on plain values and by the player.
