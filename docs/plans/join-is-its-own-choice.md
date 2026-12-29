---
id: 624
title: Joining a game someone plays on another device is a choice of its own
status: done
created: 2026-12-29
updated: 2026-12-29
---

# Joining a game someone plays on another device is a choice of its own

Asked 2026-12-29: with a child playing a split-screen game on the Ally, streamed from Fedora, it isn't clear whether the Mac
offers to join as the second player.

## What the player sees

- Play on a game its paired openSU is running, on the page, a tile's menu and Now playing, says
  **Join or continue**.
- It asks on the device in hand: **Join**, **Continue here**, Cancel. For another game of that openSU
  the same question also has **Close it and play**.
- Join always asks the one playing for a seat beside the others, also from the same profile, and
  never takes a seat.
- Continue here keeps its rules: a profile that plays there moves without a question; another
  profile takes over from a guest only once that guest allows it.
- Taking an invitation joins without the question.

## How

- `BusyHost` is the one place that asks; `RemoteSeat` carries the answer (`Choose`, `Beside`, `Own`,
  `TakeOver`).
- `PlayChoice` and `PlayRequest` have `join`. With it `RemotePlay::offer` skips `continueSeat`. The
  joined seat is not linked when the profile has a seat there already, so a later Continue here finds
  the right one. A device whose own seat is held gets it back. An older openSU ignores the field and
  answers as before.

## Progress

Built 2026-12-29. Shown with two paired hidden openSUs of one linked profile: the page reads Join or
continue, the question comes up for the running game and for another, and Join asks at the host and
gives a second seat while the host's player keeps its own. `lan_node_test` covers the wire field. Not
shown yet: a real split-screen game with three devices (one hosting, one playing, one joining).

2026-12-29, issue 636: on the details page the question became two rows, Join first and Continue here after it. The
question stays where there is one button.

Until the host's news arrives (about a second after its game starts), Play there still starts as
before, without the question.

Left: a game played at the host itself, not from a guest, moves to another profile's Continue here without a question
(`RemotePlay::continueSeat`), so that a game left running is reachable with no one there. The host should show the question
and let the game go when no one answers it.
