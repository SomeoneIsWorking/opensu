---
id: 624
title: Joining a game someone plays on another device is a choice of its own
status: planned
created: 2026-12-29
---

# Joining a game someone plays on another device is a choice of its own

Asked 2026-12-29: with a child playing a split-screen game on the Ally, streamed from Fedora, it isn't clear whether the Mac
offers to join as the second player.

## What it does today

- Play on the same Fedora game asks to join. The question goes to the device being played on (`RemotePlay::passAsks`), and
  Let in makes the Mac the next player with the same picture. Nothing on the Mac's page says Play will do that.
- When both devices play as the same profile, Play moves the game to the Mac without a question
  (`RemotePlay::continueSeat`), and the one playing loses it.
- Play on another game of that Fedora offers Continue it here, Close it and Cancel (`BusyHost`), but no joining.
- Not shown yet with three real devices.

## What the player sees

- The page of a game being played on a paired openSU says where and by whom, and offers **Join** and **Continue here** in
  place of Play. Now playing offers the same two, and so does the question for a busy computer.
- Join always asks for a seat beside the others, also from the same profile, and never takes a seat.
- Continue here from a device other than the one playing asks there first, unless nobody holds the seat.

## How

- `PlayChoice` says which of the two is asked; an older openSU that sends neither is answered as today.
- `RemotePlay::offer` keeps `continueSeat` for Continue here and for a seat whose device left.
