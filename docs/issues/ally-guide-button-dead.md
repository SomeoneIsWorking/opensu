---
id: 314
title: The Ally's two buttons beside the screen do nothing on opensu-os
status: resolved
created: 2026-12-16
updated: 2026-12-16
---

# The Ally's two buttons beside the screen do nothing on opensu-os

Reported 2026-12-16 (ROG Ally, opensu-os): the Ally's guide button does not work.

Related: on Bazzite the Ally's Guide also went dead at times until a restart, for which holding
Start and Select stands in for Guide ([plan 152](../plans/pad-guide-chord.md),
[issue 155](guide-stand-in-misses-games.md)).

## Device

Read on the Ally over ssh, 2026-12-16 (opensu-os, kernel 7.3.8-ogc4):

- No HHD or InputPlumber runs. On Bazzite HHD read the two buttons and gave Steam Guide and its
  quick menu.
- The pad is xpad's "Microsoft X-Box 360 pad" (045e:028e). It advertises `BTN_MODE` but the Ally
  never sends it: the two buttons are not on the pad.
- `hid_asus_ally` (OGC's `drivers/hid/hid-asus-ally.c` at v7.3.8-ogc4) gives them a keyboard
  device of their own, "ASUS ROG Ally Config" (0b05:1abe, the N-KEY device's configuration
  interface), keys `KEY_PROG1` and `KEY_F16`..`KEY_F18`. Its node is `root:input 0660` with no
  `uaccess`, so the seat's user cannot open it.
- openSU opens only the pad and has no handling for those keys.

## The driver's keys (RC71L, the Config device)

`ally_raw_event` sets all four keys from byte 1 of each 0x5A report on the configuration interface:

| Byte 1 | Key | Button (HHD's name) |
| --- | --- | --- |
| 0xA6 | `KEY_F16` | the left button, Command Center ("left", which HHD makes Guide) |
| 0x38 | `KEY_PROG1` | the right button, Armoury Crate, short press ("right", HHD's quick menu) |
| 0xA7 | `KEY_F17` | the right button held |
| 0xA8 | `KEY_F18` | the right button let go after a hold |

- Holding the left button makes the MCU send Ctrl+Alt+Del on its keyboard interface; the driver
  does not catch it.
- The MCU sends one report per press, none on release (HHD presses its own release a moment later).
  The driver's key therefore stays down until the next report of any other code, and a second press
  of the same button may reach evdev as nothing. To be seen with `evtest` on the Ally.
- The Ally X (RC72LA) carries the same codes on its own pad device, or `BTN_MODE` and a Guide+A
  tap with its `qam_mode` set; the Xbox Ally (RC74XA) uses 0xA0 for the quick menu and adds
  `KEY_F21`/`KEY_F22`.
- Which name belongs to which side is from HHD and Bazzite's docs, not yet seen on this Ally.

## Decision (2026-12-16)

The whole OS should see Guide, so the fix is not openSU's shell reading the keys: an openSU pad
service owns the pads for the whole OS and merges the Config device's keys into the Ally's pad
([plan 317](../plans/os-pad-service.md)). The left button is Guide and the right button the quick
menu, as Steam has them on Bazzite.

A daemon of openSU's own reading the kernel driver takes HHD out of the chain, but the Bazzite-era
dead Guide was never traced to HHD. One known cause stays: a boot that finds the MCU off has no
N-KEY device, so no Config device and no Guide (opensu-os `docs/issues/ally-mcu-nkey-missing.md`).
The service must pick the Config device up when it appears after a wake.

## A game sees two pads (2026-12-16)

Reported 2026-12-16 (ROG Ally, opensu-os): a game started from openSU finds two controllers, the
Ally's own "Microsoft X-Box 360 pad" and openSU's "opensu virtual pad".

Cause: `gamepad/evdev_pads.cpp` `EvdevPads::hold` tells the game's SDL to keep only 045e:028e, the
Xbox 360 id openSU's virtual pads carry, and the Ally's pad (xpad, 045e:028e) carries it too. The
grab keeps the real pad's input from the game, not its node from SDL's list. The pad service does
not change this alone: the real pad's node stays open to the user's programs. The fix is the shell's
virtual Xbox pads taking an Xbox id no connected pad (nor a service pad) carries, as its DualShock 4
already does, and the game told to keep only that id. Acceptance: a game started from openSU on the
Ally lists exactly one pad per physical controller.

## Fix, built (2026-12-16)

- Two pads: `EvdevPads::hold` and `EvdevPads::keep` give the shell's virtual Xbox pads the first
  Xbox id (045e:028e, 045e:02ea, 045e:0b12) no connected pad carries
  (`VirtualPad::xboxBeside`), and the game keeps only that one. `tests/gamepad/pads_test` checks a
  fake 045e:028e pad gets a game told to keep 045e:02ea.
- The buttons: `opensu-pads` ([plan 317](../plans/os-pad-service.md)) grabs the Config device and
  plays `KEY_F16` as a Guide tap and `KEY_PROG1` as Guide + A on the Ally's service pad.
- opensu-pads runs as a system service: the Config device stays root's, and a udev rule takes
  `uaccess` from the pads it serves, so a program outside openSU sees one pad per controller.
- Still to show on the Ally once opensu-os installs the unit and the rule.

## The kernel driver (2026-12-17)

opensu-os plan 25's `asus-ally-pad` replaces the Config device and openSU's merging: Guide is
`BTN_MODE` on the pad itself, the right button `KEY_PROG1` (openSU's quick settings), each a
press and release per tap. On firmware 321 a Guide tap is one `0x5a 0xa6` report and its long
press only the N-KEY keyboard's Ctrl+Alt+Del, sent once at the threshold with nothing on release,
which the driver reports as `KEY_PROG2`. openSU holds Guide from that until the next button is let
go, so the long press plays Guide's chords. Proof waits on the kernel in opensu-os's image.

## Shown (2026-12-17)

On the Ally's image 4701ff3c (kernel 7.3.8-ogc4.1.opensu2, opensu-os plan 25) with openSU 0.7.2-251
and later, the player confirmed: Guide opens the Guide menu once, the right button opens the quick
settings and nothing else, M1 and M2 work, and holding Guide then pressing Up several times raises
the volume each time. The chip's long-press threshold is fixed by its firmware, so the hold takes
its time to start.
