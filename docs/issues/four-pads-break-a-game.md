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

A game should see as many controllers as there are players, with the rest appearing when somebody joins. A
static sandbox cannot add a node later, so either the game's launch masks the unused pads (a setting per game
for how many it sees, one by default where nobody has joined), or the pads are made in a folder the sandbox can
see grow. Then the launch options, Steam Input and Proton on the Ally go back to what they were.
