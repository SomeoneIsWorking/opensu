---
id: 621
title: Games imported from Lutris are openSU's own and need nothing of Lutris
status: done
created: 2026-12-29
---

# Games imported from Lutris are openSU's own and need nothing of Lutris

Asked 2026-12-29: Lutris is no longer used, and it and its files are to go from the PC and the Ally. openSU has to stand on its
own there first. Lutris itself is removed by its owner, not by openSU, and only when no game needs it.

Today an imported game keeps only Lutris's id for it (`own-games.json`: `origin`, `originId`), and openSU reads the program,
arguments, prefix and environment from Lutris's database and YAML on every listing
(`own_games.cpp:Provider::takeFromLutris`). A `.exe` in the games folder that Lutris has too is treated the same way. Without
Lutris's files all of them stop.

- **Import once.** An imported game is written down whole: program, arguments, folder, prefix, environment, DLL overrides,
  its Steam app. After that it is a game like one added by hand: Change file works, and nothing of Lutris is read for it.
- **The ones already imported** are taken over the same way at the next listing where Lutris's files are still there, and so is
  a games-folder `.exe` that Lutris has. An entry Lutris no longer knows is kept and says what is missing.
- **The prefix stays where it is**; it holds the saves. openSU never moves or copies it.
- **The Wine version is openSU's**: the newest GE-Proton or the player's pick, not Lutris's. `lutris:rungameid` is not used
  any more; a game on an emulator of Lutris's is a ROM openSU lists itself.
- Import from Lutris stays in Add a game for who has it.

Here: on the PC eight imported Windows games share `~/wineprefix`. On the Ally none is imported, but the games folder has
Supraland, SpongeBob, Cuphead FPS, My Little Universe, Ys X and The Smurfs – Dreams, which Lutris keeps in `~/.wineprefix`.
Smurfs ran on GE-Proton10-34 through Lutris ([110](../issues/smurfs-dreams-no-controller.md)).

Done when each of these starts with Lutris's folders out of sight, and its saves are there.

## Built (2026-12-29)

- `own::Records::keepLutris`, at the start of each listing, writes down what the records lack while Lutris's database is
  there, in one atomic write: how each entry with only Lutris's id starts (`startKept` marks it done), and once, as
  `folderStarts`, how every `.exe` Lutris has starts, whether its file is there at that moment or not. With nothing lacking
  Lutris's files are not opened. A hidden run does this in its own copy of the records.
- A games-folder `.exe` is looked up in `folderStarts` by its path. They are in `own-games.json` and not in the settings,
  which hold the player's choices and belong to the main loop: a listing runs off it, and one file keeps the take-over whole.
- An entry Lutris no longer has says so and offers Change file; it then starts in a new prefix.
- Lutris's variables for every game and for the runner are kept as well, and a value its YAML folds over lines or escapes is
  read whole.
- Automatic no longer asks what Lutris uses, nor takes its `umu-run`. Lutris's Wine builds can still be picked.
- A game added to Lutris after the take-over is imported with Add a game; its `.exe` in a games folder alone starts in a
  prefix of its own.

Checked by the `own_games` test (entries whole, the second listing with Lutris's folders gone the same and nothing written,
a missing game, a games-folder `.exe`). On the PC's own
library (its records copied, the library read in place) the eight imported games start with the same program, arguments,
folder, prefix and environment before the change, at the take-over and with Lutris's folders out of sight; a hidden run
without them shows ELDEN RING with its file, Play and Change file.

The Ally's library, listed the same way: Supraland, SpongeBob, Cuphead FPS, Ys X and The Smurfs – Dreams start by themselves in
`~/.wineprefix` with Lutris out of sight. Lutris is not installed there any more, so all of them but Ys X could not start before.

My Little Universe's program is two folders down, where the scan of a games folder does not look. Since 2026-12-29 a kept start that lies
deeper in a games folder is listed as its game, unless something was found in the same subfolder; nothing has to be imported by hand.

Settled on 2026-12-30 by reading the entries, as the player asked; no more games are started for it:

- All eight on the PC and all six on the Ally have their program, prefix and environment in openSU's records, their files are there, and
  none names a path of Lutris's or a Wine build. They run on the newest GE-Proton openSU keeps itself (11-20). Nothing in openSU or in
  either prefix names GE-Proton10-34.
- Lutris had filled `system32` and `syswow64` of both prefixes with links into its own runtime folder: the DirectX extras (d3dx, 94 files)
  and on the PC `nvofapi64.dll`. Each link was replaced by a copy of the file it led to. No other link into Lutris's folders is left.
- Before that, hidden and with the saves unchanged, these started without Lutris: ELDEN RING, Little Kitty, Big City, Supraland,
  SpongeBob and Cuphead FPS. Need for Speed: Most Wanted ended after a few seconds, which is left alone unless the player asks.

Lutris's data, cache and launch scripts were deleted on both machines the same day on the player's yes, and GE-Proton10-34 on the Ally.
The PC's `lutris` package is the player's to remove. Both prefixes stay: they hold the saves.

openSU does the same with the links itself since 2026-12-30, so removing Lutris after the import costs no game its DLLs: while
Lutris's data folder is there, each prefix of the player's own games gets the files in place of its links into that folder
(`library::lutris::replaceLinks`), once a run, off the main loop, never while a game runs or in a hidden run
(`app::PrefixUpdates`). A link whose file is gone already stays as it is. The `prefix_updates` test shows the DLL still there
once Lutris's folder is deleted. It was not seen on a real library: neither machine has Lutris's folder any more.
