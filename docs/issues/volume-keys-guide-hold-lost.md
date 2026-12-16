---
id: 335
title: Volume keys and holding Guide stopped working on the Ally after the session restart
status: open
symptom: on the Ally in openSU's session, the volume keys change nothing and a Guide hold opens nothing
state_items: []
tags: [input, ally, session, pads]
created: 2026-12-16
updated: 2026-12-16
---

# Volume keys and Guide hold do nothing on the Ally

Reported 2026-12-16 on the Ally, relayed by the coordinator. Since plasmalogin's restart at 21:47
signed in to openSU's session (openSU 0.7.2-233), with a game started from it
(`opensu-94078-game-0.scope`, `~/Games/vagrant_port/play.sh`), the volume keys do nothing and
holding Guide opens nothing. Not yet known whether it happens only with the game in front or
everywhere. opensu-pads (the image's build) logged at 21:46:57 that the seat's openSU borrows the
controllers.

To find: where the volume keys and the Guide hold are lost (opensu-pads, openSU's shortcut router,
or the game's port grabbing the evdev devices), with and without the game in front.

## Cause

Reproduced 2026-12-16 22:00 on the Ally with the game in front, by injecting real events through a
uinput keyboard and pad (`scratch/335/inject.py`, run on the Ally): `KEY_VOLUMEUP` left the volume
at 55% and `/state` showed no volume change; an injected pad's Guide held 1.2 s showed the chord
list (`chordHint` `guide`), so the hold path itself works.

- Volume keys: nothing in openSU's session bound them. `input/shortcuts` shipped only Ctrl+Up,
  Ctrl+Down, Ctrl+M and the Guide chords for the volume, and `input/key_names` and `app/sdl_keys`
  had no code for the volume and mute keys, so neither the shell's window (SDL) nor the game-time
  watcher (`session/game_keys`, XInput2 raw keys by X keysym) could see them. On the desktop
  Plasma handles them, which is why they worked before the switch to openSU's session.
- Guide hold: the Ally's Guide is the left button beside the screen, which `hid_asus_ally` reports
  on the `ASUS ROG Ally Config` device as a key with no release of its own (`KEY_F16`; the MCU sends
  one report per short press and other codes, `KEY_F17`/`KEY_F18` or Ctrl+Alt+Del depending on its
  mode, for a long press). `gamepad::HandheldButtons` plays `KEY_F16` as a Guide tap and ignores the
  rest, so a hold is never seen as one. Not fixable in openSU: the MCU does not report the hold.
  The proper fix is the one-device kernel driver, opensu-os plan 25; until then the Start + Select
  stand-in gives a held Guide.

## Fix

The volume and mute keys are keys openSU knows (`keys::VolumeUp`, `VolumeDown`, `Mute`: SDL's
scancodes, X's `XF86AudioRaiseVolume`/`LowerVolume`/`Mute`, evdev's `KEY_VOLUMEUP`/`DOWN`/`MUTE`)
and shipped bindings of Volume up, down and mute, beside the Ctrl keys, so the shell and the
game-time watcher both act on them.

## Power button

2026-12-16 about 22:05 the player pressed the Ally's power button in openSU's session: the Ally went
quiet (no ssh) and the player saw no sleep animation. To check once it is awake: whether logind
suspended it (`HandlePowerKey`), as it should with no desktop to show an animation, or whether the
key took another path. The power key comes from its own device (`Power Button`), not the Config or
N-KEY devices, so it is likely a separate matter from the volume keys and the Guide hold.
