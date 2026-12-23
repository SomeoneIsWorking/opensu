---
id: 38
title: The player's own games: Add a game
status: resolved
state_items: S045
created: 2026-10-27
updated: 2026-12-23
---

# The player's own games: Add a game

Status: partial. Built and shown in the hidden product on the player's real setup (below). Project
state S045.

Requested: how to add games that are not Steam, GOG, Epic or emulated. Then: on adding a game, guess what it is, tested on the games in the player's games folder, and the player picks the program, not the folder.

## What it does

- Library's Add page has an Add a game row. It offers "Choose a file"
  and, when there are any not imported yet, "Import N Steam shortcuts" and "Import N Lutris games".
  Each opens a pick list: a switch per game, all on at first, Select all, Deselect all, Undo of
  each change and Import selected, which adds only the games chosen; Back adds nothing.
- Choose a file opens the folder chooser in file mode: folders and the files `own::kindOf` accepts
  (an executable, a `.sh`, an `.AppImage`, a Windows `.exe`); the Path field takes a typed path.
  The picked file is what launches.
- Add a game also takes a shortcut (`.lnk`, `.url`, `.desktop`, `folder::shortcutEntry`): the entry
  starts what it names, with its arguments and folder, and its name is the first clue.
- Add a game folder keeps a folder in step with the library (`docs/guide/stores.md`).
- The file is identified on a worker (`library/game_identify`): clues on disk first
  (`steam_appid.txt`, a GOG `goggame-*.info`, a `.desktop` entry that starts the file, the folders
  above it up to a library folder such as `Games` or `AppImages`, skipping `Game`, `Binaries`,
  `Win64` and the like, the .exe's version resource unless it is an engine placeholder such as
  `BootstrapPackagedGame`, the file's name without build words such as `_Steam`), then each clue
  in Steam's store search (no key) until one equals a store title word for word
  (`titles::titleWords`: "Devoid" is not "De:Void"), or the
  app of `steam_appid.txt`. The confirm card says the platform, the Steam app and where the title
  came from, with the title in a field; Done adds, Close does not.
- An entry is kept in `<data dir>/own-games.json`, never in the game's folder; ids are never given
  twice, so a removed game's cover, last played and prefix never reach a new one.
- A Windows `.exe` runs under `wine::prepare`'s runner (pin, pick, Automatic) as `umu-run <exe>` or
  `<wine> <exe>`, always in `<data dir>/wine-prefixes/own-<n>`, started in the file's folder. A
  non-executable script runs through its `#!` interpreter; a non-executable AppImage or program says
  to `chmod +x` it. A missing file points at Change file.
- Art, no key needed (`ArtworkFetcher::fetchOwn`): the Steam app on record (never one found by
  the title, which names other games too: Devoid is not De:Void or DEVOID), from the plain CDN paths else the hashed art `GetItems` names (`fetchSteam`;
  apps released lately 404 on the plain paths), then `artwork::confidentMatch`'s box art (cached
  under `artwork/own/<n>-<title>.jpg`), then SteamGridDB by title through `CoverFitter` when
  connected. The game's own icon is read from its files first (`artwork/game_icon`, kept as
  `artwork/icons/<n>-<file>.png`), so a tile shows it while a cover is looked for and when none
  comes. Old-style `.icns` elements (RLE) are not read, only PNG ones. A retyped title on the confirm
  card drops the store's match, so the title typed is what is looked up; a `steam_appid.txt` stays.
- Imports, read only: Steam's `userdata/*/config/shortcuts.vdf` (binary KeyValues, `vdf/binary`),
  and Lutris's `pga.db` opened `immutable`. openSU starts a Lutris game itself when its runner is
  `linux`, or `wine` on Lutris's `ge-proton` with an absolute `game.prefix`: `game.exe`, `args` and
  `working_dir`, `system.env` and `wine.overrides`, read on each listing and never saved, under the
  runner Settings › Wine resolves. Lutris's other options (its Gamescope, pre-launch scripts) are
  not read. A game on a Wine build stays with Lutris, since a Proton build would upgrade the prefix
  under it; so does any other runner (`lutris lutris:rungameid/<id>`). A Lutris game is the
  Steam app Lutris knows it as: its Steam service id, a Steam runner's `game.appid`, or
  `system.env.GAMEID` (`umu-<id>` or the bare id) in `games/<configpath>.yml`. An entry imported
  before that was read takes it from Lutris on each listing; a match the entry keeps wins.
- Match a different game, on a game's details and as X in Choose artwork: Steam's store
  search for the title, dropping its last words while it finds none, or a name typed after X;
  up to eight apps, each with its Steam portrait (else header, else its hashed art) under the
  cache's `artwork/match/` and its release year from `appdetails`, and for an added game up to
  eight box arts from `artwork::boxArtSystems`, kept as `box:<system>/<title>`; the current match
  is ticked. A keeps
  the app as the game's `match` setting (`library/match_pick`, `game-settings.json`), which the
  Steam cover (`artwork/own/<n>-<app>.jpg`), the SteamGridDB lookup and the umu GAMEID follow;
  the entry's `steamAppId` stays what it was identified as when added. Store games and ROMs are
  matched the same way (`docs/project-state.md`, S045).
- A fitted SteamGridDB cover is kept with its lookup (`fitted/<id>.for`: Steam app and title);
  one fitted for another lookup, or kept without one, is dropped and fitted again. Cause of the
  Resident Evil 4 Remake showing the 2005 game: `lutris_games.cpp:lutrisGames` read only the name,
  so the game had no Steam app and `SteamGridDb::covers` took the first title match.
- Details of an own game: a File fact (or "Runs through: Lutris"), no Wine prefix row and no
  Uninstall, plus a Steam app fact, Match a different game, Rename, Change file and Remove from library, which asks first and says the file
  stays. After a removal the focus goes to the tile now in the removed game's slot; when the last
  one goes, its library (Linux or Windows) goes with it and Library is focused on the tile now in its slot.

## Checked on the player's setup

Hidden openSU from the worktree build in a headless Gamescope, real XDG dirs, children with
`WAYLAND_DISPLAY` empty and `DISABLE_LSFG=1`, driven through the control channel
(`scratch/own-games/run.py`). Frames in `scratch/own-games/frames/`.

Each game's real executable in `/mnt/Boy/Games`, picked by typed path (`r6-confirm-*.png`, the
grid with covers `r6-your-games.png`):

| File | Guessed title | Steam app | Platform | Cover | Right |
| --- | --- | --- | --- | --- | --- |
| `Clair Obscur - Expedition 33/Expedition33_Steam.exe` | Clair Obscur: Expedition 33 | 1903340 | Windows | Steam | yes |
| `ELDEN RING/Game/eldenring.exe` | ELDEN RING | 1245620 | Windows | Steam | yes |
| `Lies of P/LOP.exe` | Lies of P | 1627720 | Windows | Steam | yes |
| `Little Kitty, Big City/Little Kitty, Big City.exe` | Little Kitty, Big City | 1177980 | Windows | Steam | yes |
| `Need For Speed Most Wanted Remaster Edition/speed.exe` | Need For Speed Most Wanted Remaster Edition | none | Windows | placeholder | title yes; the 2005 game is not on Steam |
| `Resident Evil 4/re4.exe` | Resident Evil 4 | 2050650 | Windows | Steam | yes |
| `Sackboy - A Big Adventure/Sackboy.exe` | Sackboy: A Big Adventure | 1599660 | Windows | Steam | yes |
| `X-Men Legends II/XMen2.exe` | X-Men Legends II | none | Windows | placeholder | title yes; not on Steam |

- Little Kitty, Big City launched from its details under GE-Proton11-11 in
  `wine-prefixes/own-6` and showed its window (`r8-play-Little Kitty, Big City-gamescope.png`, the
  game's loading screen from Gamescope's PipeWire stream); closed from the Guide menu.
- `~/AppImages/nebula-reset.appimage`, added by typed path, showed its title screen
  (`r4-play-Nebula Reset-gamescope.png`).
- `~/Games/ApeOut/ApeOut.exe` (added by browsing, `r1-*.png`) ran under GE-Proton but exits: the
  copy has no `UnityPlayer.dll` (Proton log), so it is a broken install, not a launch fault.
- Imported 12 Steam shortcuts and 9 Lutris games (`r9-*`); removed two entries through Remove from
  library (`r9-remove-ApeOut.png`).
- Nothing was written in `/mnt/Boy/Games`. Afterwards `own-games.json`, `wine-prefixes/` and
  `artwork/own/` were deleted and the test runs' `lastPlayed` entries taken out, so the library is
  as it was.

## Not reached

- SteamGridDB art for own games: SteamGridDB is not connected on this machine.
- Launching a Steam-shortcut entry.
- Imported entries are not identified; they keep the title Steam or Lutris gives and have no cover
  until Choose artwork.
- Epic's `.egstore` metadata is not read (it holds no title).

2026-12-23: shown on the player's setup as described above. SteamGridDB is connected there since (32) and
covers own games; matching an imported entry is in its details page's More (Match a different game).
