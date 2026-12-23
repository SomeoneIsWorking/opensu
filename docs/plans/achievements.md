---
id: 99
title: Achievements
status: in-progress
created: 2026-11-26
updated: 2026-12-23
---

# Achievements

Asked by the player (2026-11-24): achievements wherever possible, such as Steam's and
RetroAchievements.

## Design

- A game's page has a row, "Achievements 12 of 40", when the game has any. It opens a page listing them with
  picture, name, text and when each was unlocked: unlocked ones first, newest first, then the locked ones in the
  game's order. A secret one hides its text until it is unlocked.
- While a game openSU started is played, an achievement it unlocks shows as a notice over the game, with its
  picture and name.
- Every source gives the same list (`library::Achievement`), so the page and the notice know no store.

## Phases

1. Steam's list from the files the Steam client keeps (`src/library/steam_achievements.*`): no sign-in and no
   network. The page and its row.
2. The same for a game played through fumarole: it already loads and stores achievements for the game it runs, and
   has to keep the list and the values where openSU reads them.
3. The notice while playing, from the values changing.
4. RetroAchievements for ROMs the runner plays: rcheevos (MIT) in `opensu-retro`, with the player's own account.
5. Other stores that give achievements to the player's sign-in (GOG, Epic).

### RetroAchievements (phase 4)

- rcheevos (MIT, `RetroAchievements/rcheevos`, 12.5.0) is pinned by commit and built into `opensu-retro`; its
  `rc_client` holds the login, the game's set, the progress and the unlocks.
- Memory: the runner answers `rc_client`'s reads through `rc_libretro`, from the core's memory map
  (`RETRO_ENVIRONMENT_SET_MEMORY_MAPS`, which `CoreEnvironment` has to take) or else its system RAM and save RAM.
- Each frame that is really run calls `rc_client_do_frame`; a frame run again after a netplay rollback does not, a
  paused game calls `rc_client_idle`, and a state loaded resets its tracking.
- Softcore only at first: openSU loads states, fast-forwards and plays netplay, all of which hardcore forbids.
- The account is the player's: signed in once in Settings with name and password, which goes to RetroAchievements and
  is not kept. The token it answers with is kept in the secret store and handed to the runner in the environment of
  the launch, never on its command line. Each player profile may have its own.
- The runner tells the shell what it unlocked and the game's list over its control channel, as
  `library::Achievement`s; the shell shows the notice and keeps the list for the game's page, so the page works while
  the game is not running.
- Requests go through the runner's own HTTP client with a user agent that names openSU and its version, as
  RetroAchievements requires. The game's hash is all it is told about a ROM.
- A core or a system RetroAchievements has no set for shows nothing and says nothing.

Proof: a homebrew ROM with a published set, a test account of the player's choice, one unlock seen as a notice, on
the page and on the site.

## State

- 2026-12-23: phases 1 to 3 are built: the row and page on a game's page, for Steam and for fumarole (which keeps
  the same two files since its 651a91a), and the notice over the game for one unlocked while it is played. Shown in
  a hidden run with an added game matched to Steam app 960090: 127 of 156 on its page, and two unlocks written to
  its files while it ran, told one after the other.
- When several Steam accounts have played a game on this device, the values are those of the account that played it
  last.
