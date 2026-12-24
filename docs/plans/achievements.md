---
id: 99
title: Achievements
status: in-progress
created: 2026-11-26
updated: 2026-12-24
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
- Every source gives the same list (`achievements::Achievement`), so the page and the notice know no store.

## Phases

1. Steam's list from the files the Steam client keeps (`src/library/steam_achievements.*`): no sign-in and no
   network. The page and its row.
2. The same for a game played through fumarole: it already loads and stores achievements for the game it runs, and
   has to keep the list and the values where openSU reads them.
3. The notice while playing, from the values changing.
4. RetroAchievements for ROMs the runner plays: rcheevos (MIT) in `opensu-retro`, with the player's own account.
5. Other stores that give achievements to the player's sign-in (GOG, Epic).
6. A RetroAchievements web API key as another way in, for everything it can do (asked 2026-12-23, Fedora): a ROM's
   achievements and the player's progress shown before the game is ever played in openSU.

7. Achievements a game keeps itself, for a port that has its own (asked 2026-12-24 through zelda3d-revamped, whose
   two 3DS games RetroAchievements lists without a set).

### RetroAchievements (phase 4)

- rcheevos (MIT, `RetroAchievements/rcheevos`, 12.5.0) is pinned by commit and built into `opensu-retro`; its
  `rc_client` holds the login, the game's set, the progress and the unlocks.
- Memory: the runner answers `rc_client`'s reads through `rc_libretro`, from the core's memory map
  (`RETRO_ENVIRONMENT_SET_MEMORY_MAPS`, which `CoreEnvironment` has to take) or else its system RAM and save RAM.
- Each frame run calls `rc_client_do_frame`, a paused game `rc_client_idle`, and a state loaded or a reset starts its
  tracking over. A netplay session has no achievements.
- Softcore only at first: openSU loads states, which hardcore forbids.
- The account is the player's: signed in once in Settings with name and password, which goes to RetroAchievements and
  is not kept. The token it answers with is kept in the secret store and handed to the runner in the environment of
  the launch, never on its command line.
- The runner writes the game's list, with what is unlocked, into a file beside its saves, again at each unlock; the
  shell reads it as it reads Steam's files, so the notice and the page need nothing else and the page works while the
  game is not running.
- Requests go through the runner's own HTTP client with a user agent that names openSU and its version, as
  RetroAchievements requires. The game's hash is all it is told about a ROM.
- A core or a system RetroAchievements has no set for shows nothing and says nothing.

### Either sign-in (phase 6)

- One sign-in is held at a time, by password or by web API key; the password can be added to a key's later. Both read
  every ROM's list and the player's unlocks from its file's hash, whichever emulator plays it.
- Only the password's token unlocks: RetroAchievements' server takes unlocks and play sessions with that token alone
  (its `BaseAuthenticatedApiAction`), and the web API gives an achievement's condition only as a checksum, so a game
  cannot be watched with it either. The settings row says so.
- The key is sent as the web API wants it, in the address, over HTTPS; no log line and no error names the address.
- The token's list tells what is unlocked but not when; a time already known is kept.
- A signed-in built-in runner owns its game's file while it plays, so an unlock on its way is not undone by an older
  answer. A game in another emulator that is signed in itself is asked every 3 minutes, so its unlocks are told too.
- A file RetroAchievements knows only as incompatible or untested shows none.

### A game's own (phase 7)

- openSU starts a native game the player added with `OPENSU_ACHIEVEMENTS_FILE`, a path in openSU's own data folder. A game that has
  achievements writes its whole list there in the format of `src/achievements/achievement_file.*` at its start and at
  each unlock, replacing the file whole; one that has none ignores it.
- The game's own save stays the authority on what is unlocked, so a game played outside openSU is right at its next
  start here. openSU only reads the file.
- A picture is an https address or the absolute path of a file the game installs or unpacks.
- Its list goes before that of the Steam app the game is matched to.
- The file is `{"achievements": [...]}`, each with `id`, `title`, `text`, `picture` and `lockedPicture`, `secret` when
  its text is hidden until unlocked, and `unlocked` in seconds since 1970 once it is; left out while locked.

Proof: a homebrew ROM with a published set, a test account of the player's choice, one unlock seen as a notice, on
the page and on the site.

## State

- 2026-12-23: phases 1 to 3 are built: the row and page on a game's page, for Steam and for fumarole (which keeps
  the same two files since its 651a91a), and the notice over the game for one unlocked while it is played. Shown in
  a hidden run with an added game matched to Steam app 960090: 127 of 156 on its page, and two unlocks written to
  its files while it ran, told one after the other.
- 2026-12-23: phase 4 is written: `achievement_client` in the runner, which keeps the ROM's list beside its saves
  (`<rom stem>.achievements.json`, `src/achievements/achievement_file.*`), Settings › Achievements with the sign-in,
  and the page, row and notice reading that file as they read Steam's. A game played with others over netplay
  unlocks nothing, as a frame guessed wrong and run again could count. Shown in a hidden run with a server standing
  in for RetroAchievements: a wrong password told, the sign-in kept, uCity on mGBA recognised, one unlocked after ten
  seconds, told over the game and on its page. The proof with a real account waits for the player's.
- 2026-12-23: phase 5 is written: an installed GOG or Epic game's list is its store's own answer for the signed-in
  account (`src/app/online_achievements.*`), asked when its page is opened (at most every 10 minutes), every 3 minutes
  while it is played and once more after it. Epic's games unlock theirs themselves. GOG's unlock theirs only through
  GOG Galaxy, which does not run here, so what openSU shows of them was unlocked elsewhere.
  Both stores' real answers were read for the player's accounts (63 for Death Stranding on Epic, 12 for Flashback and
  20 for Absolute Drift on GOG); the page itself is proven against a stand-in for both stores, not yet seen with a
  real store game.
- 2026-12-23: phase 6 is built: Settings › Achievements takes the web API key or the password, and a ROM's list comes
  from its file's hash without playing it. Shown in a hidden run with a server standing in for RetroAchievements: a
  wrong key told, the right one kept (0600, in no log), the Achievements row arriving on uCity's open page (1 of 3),
  its list with the unlock's day, and the password added to the key afterwards. Not yet seen with the real site.
- 2026-12-24: phase 7 is built (`ShellApp::achievementsOf`, `WebPictures::want` taking a file on this device). Shown
  in a hidden run with a script as the added game: the one it unlocked while it ran told over it with its picture,
  the one unlocked before not told again, and "2 of 3 unlocked" on its page. The Zelda 3D port's own files
  (92 achievements, zelda3d-revamped bedcab9) read and show right the same way,
  and its app started by openSU had an unlock told once with its picture.
- When several Steam accounts have played a game on this device, the values are those of the account that played it
  last.
