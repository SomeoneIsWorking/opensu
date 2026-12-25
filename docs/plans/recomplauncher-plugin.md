---
id: 550
title: A recomp plugin that does RecompLauncher's job, and no double space for recomps
status: planned
created: 2026-12-25
---

# A recomp plugin that does RecompLauncher's job, and no double space for recomps

Asked 2026-12-25 (device not stated): add a RecompLauncher plugin to openSU. Made clear the same day:
the plugin takes RecompLauncher's place; RecompLauncher is not installed and openSU does not call it.

Also that day, the one worry: most recomps extract their assets, so the ROM and the assets together
take at least twice the space. Two ways out, chosen per game: change the recomp to read from the ROM
without extracting (already done by the player for some recomps), or delete the ROM after extraction,
since the recomp is the better way to play, copying the saves from the emulator first. A recomp would
need a flag that says it extracts and takes the double space.

## What is there to build on

Read in RecompLauncher's source and docs on 2026-12-25; nothing was run.

- `recomplauncher.json` in a recomp's own release describes its files, setup step, start, settings and
  saves. Its docs invite any launcher to read it, and Quiver does.
- RecompLauncher is GPL-3.0: the plugin is written from the documented format, never from its code.
- Its catalogue is on recomplauncher.com. No terms for use by other launchers were found, so the plugin
  does not read it unless its author agrees.
- openSU has the download side for emulators: `src/library/emulator_release.*` (GitHub releases, checked
  against a SHA-256) and `src/library/release_index.*` (one published file instead of GitHub's hourly
  limit). Recomps extend these owners.

## To build

1. The recomp list: openSU's own data file naming each recomp's repository, the game it is and the
   systems it runs on. Its releases join the published release index.
2. The setup file: a reader for `recomplauncher.json` covering files wanted, checks, setup step, start and
   saves. An unknown or unsupported field refuses that recomp with a reason, never half a setup.
3. Install: a recomp is offered on the details of a game whose ROM is in the library, and in a list of
   its own. openSU downloads the release from its developer, finds the ROM in the library by the hashes
   or ids the setup file names (or asks for the file), runs the setup step with progress, and adds it.
   The first download of each recomp says who made it. No game files are ever downloaded.
4. Play, update, uninstall: started and closed like any game; updates keep saves; uninstalling keeps
   the saves unless the player says otherwise. The recomp and the ROM are versions of one game
   (`game-versions.md`).
5. Space, per recomp, on the game's details:
   - Whether the ROM is still needed, from the setup file: `prepare.done` lists what the setup step
     leaves, and with all of it there the game plays without the ROM unless `start` uses `{input:...}`.
     `prepare.keeps_copy` says the step kept what it needs to run again. Where the file does not settle
     it, the recomp list may carry the answer once checked by hand; otherwise nothing is offered.
   - The sizes of the ROM and of the extracted files, side by side.
   - "Free up space": offered only when the ROM is not needed. It names the file and size, says that the
     emulator version stops working and that a later update may ask for the ROM again, and moves the file
     to the trash after the player confirms. Never automatic, one game at a time.
   - Before that, the emulator's saves for the game are always copied to openSU's backup. They go into
     the recomp too only where the formats are known to match, per game; otherwise the prompt says so.
     Saves already in the recomp are never replaced without asking.
   - A recomp that reads from the ROM is shown as taking no double space. Changing one that extracts is
     the better fix, and is work in that recomp's repository.

First step: 1 to 4 for one recomp that has a setup file and a Linux build, end to end.

Progress: none.
