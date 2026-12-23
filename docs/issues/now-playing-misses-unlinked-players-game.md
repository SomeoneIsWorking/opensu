---
id: 449
title: Now playing says no game runs while one is streamed from a paired openSU
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# Now playing says no game runs while one is streamed from a paired openSU

Seen on a hidden guest in the middle of remote play: Guide › Now playing read "No game is running".

Cause: a host names only players whose profile is linked with one of its own
(`RemotePlay::publishSeats`), and `library::runsOnItsHost` took a listing that names nobody for a game
that is not running. Tiles, the shelf and the busy question missed such a game too.

Fix: a listed game runs when its host says since when, whoever plays it; the page then names no player.

Shown 2026-12-23 on the hidden guest during play: Now playing lists Kirby & the Amazing Mirror, "On
optest-a · Just started", with Play here and Close; Close ended it on both sides.
`now_playing_controller` covers the entry without a player.
