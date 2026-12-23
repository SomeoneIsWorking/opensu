---
id: 416
title: Hello Neighbor ignores every button while four controllers are connected
status: investigating
symptom: Press Enter to continue, and neither a pad nor a keyboard gets past it
state_items: []
tags: [input, steam]
created: 2026-12-22
updated: 2026-12-23
---

# Hello Neighbor ignores every button while four controllers are connected

Reported 2026-12-22 (the Ally, openSU 0.7.2-406, Isolated Steam): a child could not play Hello Neighbor
(`steam:521890`), as no button did anything.

## Cause

Isolated mode keeps four virtual pads (`steam::isolatedPadSlots`) in the sandbox from Steam's start, so every
game sees four connected controllers with one player. The game then takes no input on its title screen. Its
makers list that screen as a known fault with controllers connected, the cure being to unplug them
(helloneighborgame.com/troubleshooting). With one pad visible it takes the pad and the keyboard at once.

## Ruled out

Each measured on the Ally: the presses reached `/dev/input/event17` and Wine held it; an Enter reached the game's
X window, which had the focus; Steam Input off for the game, and Proton 10 instead of Experimental 11, changed
nothing; frame generation was not running (Lossless.dll refused).

## The workaround before the fix

The game's Steam launch options hid the other three pads by the boot's numbers; the player confirmed it worked. Its
saves were copied first to `~/hello-neighbor-saves-2026-12-22`.

## Fix

The sandbox's `/dev/input` is a folder of the host's (`gamepad::KeptPadFolder`) with links to the kept pads, which
are bound at `/dev/opensu-pads`. The first is always linked; another is linked when a controller or a guest plays
it, so a game sees it as connected then, and stays until the next game is held. `/dev/input` itself cannot gain a
node while Steam runs, but the folder can gain a link.

Shown in the sandbox's shape on Fedora 2026-12-22: a link added while a program runs appears in it and opens, and
Hello Neighbor under Proton 10 in its container finds the pads through the links. Still to show: the game taking
input with one linked, then a second joining. Then the launch options, Steam Input and Proton on the Ally go back
to what they were.

2026-12-23: the launch options left on the Ally kept the game from starting at all once openSU had the fix: they bind over
`/dev/input/event18` to `event20`, which the sandbox's folder no longer holds, and bwrap ends with "Can't create file
/dev/input/event18: Read-only file system" (shown on Fedora in the same shape). They were taken out through the
client; Steam reads them as empty. Proton 10 and Steam Input off stay, as the child plays with them. The sandbox on
the Ally shows one linked pad, `event17`, with Steam running.

Not shown: the game's title screen taking the pad on the Ally since then, and a second controller joining.

## Checked on Fedora

2026-12-23, openSU's own Wine, a hidden run with its own stage and one pad: the pad passes the title, picks an act and
walks the player through Act 1. In one start of several the title took neither the pad nor the keyboard with that one
pad connected. A click on the title, presses during the loading, presses as the title arrives, two idle minutes and the
same order of inputs again did not bring it back, so its cause is not known; starting the game again cures it.
