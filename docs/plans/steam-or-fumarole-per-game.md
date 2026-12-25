---
id: 498
title: A Steam game installed twice is started through fumarole or Steam as the player picks
status: done
created: 2026-12-23
---

# A Steam game installed twice is started through fumarole or Steam as the player picks

The user wants Hello Neighbor on the Ally to run through fumarole while the Ally's Steam stays on for the other games
(2026-12-23). `steam::Provider::list` takes Steam's install whenever Steam has one, so fumarole's copy beside it is
never used.

- A game with an install of its own in both shows Runs through (Steam, fumarole) on its page's settings; the pick is
  kept per game. Steam stays the default: the other games' saves are in Steam's prefixes.
- Launch, close, the Wine rows, Workshop, updates, saves and uninstall follow the pick, as they do for a game only one of
  them has.
- Picking the other one says that the two keep saves of their own; copying them across is the player's choice there.
- Shown on the Ally with Hello Neighbor: picked fumarole, started from Play with the mod and the progress.

## Progress

2026-12-23: built. `Game::steamAndFumarole` marks such a game, `steam::CopyPicks` holds the picks, and
`steam::Provider::list` plays the picked copy, so everything that asks `Game::fromFumarole` follows. Not shown on the
Ally yet, and copying the saves across is not offered there.

2026-12-24, on the Ally: Hello Neighbor, picked fumarole, starts through openSU with fumarole's copy. Its main menu has
Continue, Load lists the three autosaves of Dec 22, and Modding › The Neighbor offers `BP_ToyBoxNeighbor`. Nothing was
loaded, so the saves are as the player left them. Left: copying the saves across, offered where the other copy is
picked.

2026-12-25: done without offering to copy the saves across. Where a game has Steam Cloud, Steam and fumarole each keep
its saves in step with it, so they meet there; for any other game openSU does not know which files are its saves. The user has
since decided not to use Steam's client on any device (536), which leaves one copy to play.
