---
id: 308
title: See what is running where, and resume, take over or close it
status: planned
created: 2026-12-15
---

# See what is running where, and resume, take over or close it

Asked 2026-12-15 (Fedora PC): the user starts a game on the PC, turns the TV off and picks up
another device to carry on remotely, but nowhere shows the game running on the paired PC. The same
place should show a game running on this device itself (after going back to the library during
play), so every running game and where it runs is visible, with taking it over or closing it.

## Design

- One "Now playing" place, reachable from Home and from the Guide, listing every running game this
  openSU can see: its own (local) and each paired device's, with the device's name, the game's
  cover, how long it has run and who is playing (a guest's seat or nobody).
- Per entry: Resume (local) or Play here (stream it from the paired device), Take over (plan 283,
  d5b4a7da's seat take-back), and Close, each offered only when the pairing's permissions
  (plan 164) allow it.
- A game running on a paired device also shows on its library tile, so it is found from the library
  too.
- Feeds from what already exists: the host's listing (`Listing::control`, `Game::hostControl`)
  and the local Handoff state; no second source of running state.

## Progress

- 2026-12-16: a paired device's running game is the one its listing names players for
  (`library::runsOnItsHost`); `ShellApp::runningGames` puts those in `RunningGames::paired`, so the
  game leads every list (plan 309's running band). Shown 2026-12-16: Kirby & the Amazing Mirror
  started on Fedora put the Ally's Kirby tile first on its Home, and closing it there put Home back
  as it was. Not built yet: the Now playing page, its entries' actions and the tile's mark.
