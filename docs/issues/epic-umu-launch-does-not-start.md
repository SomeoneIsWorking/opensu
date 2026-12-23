---
id: 291
title: Nuclear Throne from Epic does not start on Fedora
status: resolved
created: 2026-12-15
updated: 2026-12-23
---

# Nuclear Throne from Epic does not start on Fedora

Seen 2026-12-15 on Fedora, with this build hosting and the Ally as guest playing
`epic:Turaco`. The save sync ran, then "Nuclear Throne runs under GE-Proton11-17 through umu-run in
~/.local/share/opensu/wine-prefix, GAMEID umu-0". legendary started in the game's scope, and
5 s later "Nuclear Throne is over: Nuclear Throne did not start". Not yet traced.

2026-12-23: it starts on HEAD (Fedora, a hidden openSU on a copy of the player's prefix and game, GE-Proton11-19,
offline with no Epic sign-in): title, menu and character screen, and Quit from its menu. The failed run's own log is
gone and it was not seen again, so its cause stays unknown; a launcher that ends that early now says with what
status. On a machine this busy (load 35) the prefix's session took 91 s, near the 3 minutes an older openSU allowed
([451](half-made-wine-prefix.md) made it ten).

Also shown 2026-12-23 under openSU's own Wine build, in a new prefix: legendary started it, its window came up and it
ran until closed from openSU.
