---
id: 416
title: Hello Neighbor ignores every button while four controllers are connected
status: investigating
symptom: Press Enter to continue, and neither a pad nor a keyboard gets past it
state_items: []
tags: [input, steam]
created: 2026-12-22
updated: 2026-12-22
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

## In place on the Ally now

The game's Steam launch options hide the other three, by this boot's numbers:
`bwrap --dev-bind / / --dev-bind /dev/null /dev/input/event18 ... event20 -- %command%`. The player confirmed it
works. Left from the search, not needed: Steam Input off and Proton 10 for this game. Its saves were copied first to
`~/hello-neighbor-saves-2026-12-22`.

## Fix

The sandbox's `/dev/input` is a folder of the host's (`gamepad::KeptPadFolder`) with links to the kept pads, which
are bound at `/dev/opensu-pads`. The first is always linked; another is linked when a controller or a guest plays
it, so a game sees it as connected then, and stays until the next game is held. `/dev/input` itself cannot gain a
node while Steam runs, but the folder can gain a link.

Shown in the sandbox's shape on Fedora 2026-12-22: a link added while a program runs appears in it and opens, and
Hello Neighbor under Proton 10 in its container finds the pads through the links. Still to show: the game taking
input with one linked, then a second joining. Then the launch options, Steam Input and Proton on the Ally go back
to what they were.

On hold since 2026-12-22 at the user's word: no more test runs of the game. Not shown: its title screen stuck
with four controllers and passing with one. The Ally still has the settings made for the test: launch options
that hide three controllers, Proton 10, Steam Input off, and vgnUltimateMod disabled.
