---
id: 550
title: A RecompLauncher plugin, and no double space for recomps
status: planned
created: 2026-12-25
---

# A RecompLauncher plugin, and no double space for recomps

Asked 2026-12-25 (device not stated): add a RecompLauncher plugin to openSU. The one worry, the same
day: most recomps extract their assets, so the ROM and the assets together take at least twice the
space. Two ways out, chosen per game: change the recomp to read from the ROM without extracting
(already done by the player for some recomps), or delete the ROM after extraction, since the recomp is
the better way to play, copying the saves from the emulator first. A recomp would need a flag that says
it extracts and takes the double space.

## What RecompLauncher offers

Read in its source and docs on 2026-12-25; nothing was run.

- Installed recomps are in `library.json` in its data folder (`com.recomplauncher.app` under the user's
  data directory, or a portable folder beside the program): id, name, version, folder, program, play time.
- `recomplauncher --play <id>` starts a game, as its own shortcuts do. `recomplauncher://launch/<id>`
  links ask the player first, so they are not used.
- `recomplauncher.json` in a recomp's release describes its files, setup step, start and saves. Its docs
  invite any launcher to read it. The program itself is GPL-3.0: its code is not copied here.
- Its catalogue is on recomplauncher.com. No terms for use by other launchers were found.

## To build

1. A library source, one of plan 211's plugins: the recomps RecompLauncher has installed appear in the
   library and start with `--play`. Its files are only read. Checked at the start: the `--play` path
   shows no question, and closing the game from openSU ends the game.
2. Space, per recomp, on the game's details:
   - Whether the ROM is still needed, from the recomp's own setup file: `prepare.done` lists what the
     setup step leaves, and with all of it there the game plays without the ROM unless `start` uses
     `{input:...}`. `prepare.keeps_copy` says the step kept what it needs to run again.
     Without a setup file, or where it does not settle it, openSU says it does not know and offers nothing.
   - The sizes of the ROM and of the extracted files, side by side.
   - "Free up space": offered only when the ROM is not needed. It names the ROM file and size, says that
     the emulator version stops working and that a later recomp update may ask for the ROM again, and
     moves the file to the trash after the player confirms. Never automatic, never for all games at once.
     RecompLauncher has a Free Up Space of its own; the two must agree on a file already gone.
   - Before that, the emulator's saves for the game are copied to openSU's backup, always. They go into
     the recomp too only where the formats are known to match, per game; otherwise the prompt says so.
     Saves already in the recomp are never replaced without asking.
3. Recomps that read from the ROM: shown as taking no double space. Where a recomp extracts, changing
   the recomp itself is the better fix and is work in that recomp's repository.
4. A plain field for this in the shared format (extracts, and roughly how much) would be a proposal to
   RecompLauncher's author; the player decides whether it is sent.
5. Finding and installing recomps inside openSU from the catalogue, after its author agrees to the use.

Progress: none.
