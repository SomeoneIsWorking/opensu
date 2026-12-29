---
id: 621
title: Games imported from Lutris are openSU's own and need nothing of Lutris
status: planned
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
