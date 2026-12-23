---
id: 384
title: I Am Fish closes on the Ally before it shows a window
status: resolved
created: 2026-12-20
updated: 2026-12-23
---

# I Am Fish closes on the Ally before it shows a window

Reported 2026-12-20 (the Ally): I Am Fish (Steam 1472560, installed through fumarole) does not
work.

Observed on 0.7.2-385: openSU starts it under GE-Proton11-19 through fumarole and umu-run (GAMEID
umu-1472560); the game is running 3 s later and gone 4 s after that, and openSU ends the launch
with "closed before it showed a window". The game's own output is not in openSU's log.

Cause found 2026-12-20 in fumarole: its SteamStub shell cannot write fumarole's steamclient into
the suspended game under GE-Proton through umu (`WriteProcessMemory` access denied), so the game
is ended before it runs; fumarole issue 16 holds the detail. Deferred to plan 375 (Proton without
umu), as the player decided, since umu is being dropped; recheck there. Meanwhile the player plays
it through the Steam client.

2026-12-20: switched the Ally to the Steam client; Steam adopted fumarole's copy of the game
(build 7873629, both depots) with no download, and after its EULA was accepted (issue 385) the
game runs through Steam.

2026-12-20: the game runs poorly on the Ally (the player puts it down to the game's own
optimisation). Streaming it from the Fedora PC would suit it better, but there it starts through
fumarole too and would meet the same SteamStub failure; the player will take that up later.

2026-12-23, Fedora: the same failure there, right after the game's install. Rechecked without umu under openSU's
own Wine build (plan 375) on a copy of the prefix: the game reaches its main menu, with sound. Under
GE-Proton through umu it still cannot start, and openSU now says with what status its launcher ended, which
fumarole used to report as 0. Open until the own build reaches the player; not run on the Ally.

Resolved 2026-12-23: fumarole no longer writes into the game from outside its container (its issue 16, dd3d864).
Shown on Fedora in a hidden openSU on a copy of the player's prefix and game, signed in, under GE-Proton11-19
through umu: Play, a session ready in 17 s, and the main menu with the four fish. The Ally gets it with its next
fumarole; not run there, where the game plays through the Steam client.
