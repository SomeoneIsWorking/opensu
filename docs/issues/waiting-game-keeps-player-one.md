---
id: 669
title: A suspended game's pad takes player 1 from the next game
status: resolved
symptom: no button works in a streamed game while another game waits suspended
created: 2026-12-31
---

# A suspended game's pad takes player 1 from the next game

Reported 2026-12-31 on the Ally: the buttons do nothing in Clair Obscur: Expedition 33 streamed from the PC, as in
[377](remote-guest-pad-dead-in-expedition-33.md), which had another cause.

## Cause

`app/remote_play.cpp:RemotePlay::hold` keeps a seat's virtual pad plugged in for as long as its game waits. Astro Bot had
been suspended for idleness ten minutes before, so the PC had two pads of the Ally's: `event21`, held for Astro Bot, and
`event23`, made for Expedition 33. Wine's `winedevice.exe` had both open, the idle one the older. Both carry the same id, so
the filter a game is given cannot tell them apart. That the game listens to the first is inferred, not measured.

## Fix

Suspending games was taken out ([650](../plans/suspend-a-running-game.md)), so no game waits with a pad. The PC's restart, which
closed Astro Bot, left one pad there.
