---
id: 335
title: Volume keys and holding Guide stopped working on the Ally after the session restart
status: resolved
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
  No kernel driver fixes it either (opensu-os plan 25, blocked 2026-12-16): the one-device driver
  exists only for the Ally X, and the RC71L's MCU sends Command Center as one report per short
  press, its long press as its own Ctrl+Alt+Del. The Start + Select stand-in gives a held Guide.

## Fix

The volume and mute keys are keys openSU knows (`keys::VolumeUp`, `VolumeDown`, `Mute`: SDL's
scancodes, X's `XF86AudioRaiseVolume`/`LowerVolume`/`Mute`, evdev's `KEY_VOLUMEUP`/`DOWN`/`MUTE`)
and shipped bindings of Volume up, down and mute, beside the Ctrl keys, so the shell and the
game-time watcher both act on them.

## Power button

2026-12-16 about 22:05 the player pressed the Ally's power button briefly in openSU's session, and
the Ally shut down: no sleep animation, no ssh, and it needed the player to power it on. Expected: a
short press suspends, with openSU's own animation in its session; it must never power off. Top
priority. To find from the last boot's journal: whether logind's `HandlePowerKey` ran (the image's
or a kept Bazzite `logind.conf.d`), whether openSU's session failed to take the power key's
inhibitor so logind's default ran, or whether some device (N-KEY, Config) sent `KEY_POWER`.

Cause (journal of boot -1): logind's `HandlePowerKey` was systemd's default `poweroff`, and openSU's
session, unlike Plasma's PowerDevil, takes no `handle-power-key` inhibitor: "Power key pressed short.
Powering off..." at 22:03:11. The owner is the image's logind policy: opensu-os issue 26 ships
`HandlePowerKey=suspend`. openSU draws no animation of its own on suspend yet; that is a separate
feature, not built here.

## Shortcuts acted on twice over a game

Found proving the volume keys on the Ally (22:16, build 0.7.2-238): over a game one volume key press
moved the volume two steps (55% to 65%), while in the shell it moved one. `ShortcutRouter::fromKeys`
performed every non-button action (volume, quick menu) the moment the shell's window heard the key,
and the window forwards its keys to the stage, where `session/game_keys` hears the same key and
`handleGameKeys` performs it again. Every keyboard shortcut over a game fired twice (Ctrl+Tab opened
and closed the quick menu). `fromKeys` now returns those actions and `ShellApp` acts on them only
when the keys are the shell's: not while the stage has a game in front, where `handleGameKeys` owns
them.

## Shown

2026-12-16 on the Ally, openSU 0.7.2-239 in its session, events injected through a uinput
keyboard: `KEY_VOLUMEUP` in the shell 55% to 60%; with Vagrant Story Revamped in front 60% to 65%,
then `KEY_VOLUMEDOWN` twice back to 55%, one step each, the overlay up (`volumeShown`). The power
key, injected on the `Power Button` device itself (event0) after the reboot into image `ec62f229`:
logind logged "Power key pressed short" and asked for a suspend, refused only by the agents' own
sleep block (`agents-keep-awake`); no power-off.

Left open: the Guide hold on the Ally's own button, which waits on opensu-os plan 25 (the MCU does
not report the hold); the Start + Select stand-in holds Guide meanwhile. openSU has no animation of
its own when the system suspends.

## Guide hold (2026-12-17)

opensu-os plan 25's `asus-ally-pad` reports the long press as `KEY_PROG2` (the chip sends it once,
at its threshold), and openSU holds Guide from it while its chords are played: it lets go 1 s after the last chord
button is let go, 2 s after the long press if no button comes, or at a Guide tap. Hold Guide,
then press the chord's button as often as wanted (Up, Up, Up for the volume). Proof waits on the kernel in opensu-os's image.

## Shown (2026-12-17)

On the Ally's image 4701ff3c (kernel 7.3.8-ogc4.1.opensu2, opensu-os plan 25) with openSU 0.7.2-251
and later, the player confirmed: Guide opens the Guide menu once, the right button opens the quick
settings and nothing else, M1 and M2 work, and holding Guide then pressing Up several times raises
the volume each time. The chip's long-press threshold is fixed by its firmware, so the hold takes
its time to start.
