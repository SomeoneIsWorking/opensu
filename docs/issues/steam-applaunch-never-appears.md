---
id: 290
title: Baba Is You from Steam never appears when a guest plays it from Fedora
status: wontfix
created: 2026-12-15
updated: 2026-12-25
---

# Baba Is You from Steam never appears when a guest plays it from Fedora

Seen 2026-12-15 on Fedora, with this build hosting and the Ally as guest. The guest started
`lan:<fedora>:steam:736260`. Fedora's openSU started Steam in Managed mode ("logged on"), and
`steam -applaunch` for Baba Is You exited with 0. The game never showed a window: "Baba Is You did
not appear within 180s", then "Baba Is You did not start". Steam kept running afterwards. Not yet
traced.

Did not reproduce later the same day (17:49Z, ca96003b, Fedora hosting, the Ally as guest of
`lan:<fedora>:steam:736260`): Steam started in Managed mode and logged on, `steam -applaunch` exited
with 0, "Baba Is You is running" 5 s later and "shows a window" 25 s after that; the guest got
pictures. The failed run is still unexplained; it stays open until it is seen again or traced.

2026-12-25: closed, not reproduced since. It was Steam's client that started and showed no game, and Steam games are played
through fumarole now, which starts the game itself.
