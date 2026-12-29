---
id: 550
title: A recomp plugin that does RecompLauncher's job, and no double space for recomps
status: in-progress
created: 2026-12-25
---

# A recomp plugin that does RecompLauncher's job, and no double space for recomps

Asked 2026-12-25 (device not stated): add a RecompLauncher plugin to openSU. Made clear the same day:
the plugin takes RecompLauncher's place; RecompLauncher is not installed and openSU does not call it.
Then: it should have RecompLauncher's features too, and can be a program of its own, as legendary is for
Epic and fumarole for Steam.
Quiver Launcher's features may join it as well (floated the same day).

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
  limit). The program reads the same published index.

## Shape

A command-line program with no window, in its own MIT repository, that any launcher can use. It owns the
recomp list, setup files, downloads, setup, starting, updates, saves and space, and answers in JSON with
progress. openSU downloads it like its other tools, and the plugin only shows what it reports and asks
the player. "To build" below says what the two do together; everything but the screens, finding the ROM
in openSU's library and the emulator's saves is the program's.

Not a fork of RecompLauncher: its logic sits in a 1 MB source file written around its window toolkit, a
fork would be GPL-3.0 and would have to follow a fast-moving beta, and it would not bring the right to
use the catalogue either.

RecompLauncher's features to match, in order: setup from the player's files, play, update and uninstall;
freeing space; save backups; a recomp's own settings; Windows recomps through openSU's Wine; mods.
Cloud saves use openSU's own. Left out: achievements (RecompAchievements must not be built in),
usage statistics and its plugins.

From Quiver Launcher (read 2026-12-25), which covers any app released on a forge, not only recomps:

- Source ports, fan games and other projects beside recomps, so the program's scope is games released on
  GitHub, GitLab, Codeberg and the like, or in a JSON release feed.
- Any repository the player adds by address, without waiting for the list.
- A chosen version, and an optional wait before a new release is taken (Quiver's is 48 hours).
- Each download checked against the fingerprint recorded when its release first came out.
- Mods from Thunderstore as well as GameBanana.

Quiver reads the same `recomplauncher.json`, so one setup reader serves both. Quiver 4 is under the
Business Source License until each version is a year old, so its code is not used; version 3 and earlier
are MIT and may be, with attribution. No terms for others using its catalogue were found, so it is
treated as RecompLauncher's is: only with its author's agreement.

## A port with a name of its own

Raised and decided 2026-12-26: some ports, such as Dusklight, have a name and a SteamGridDB entry of their own, but
Dusklight is the same game as Twilight Princess, so the two share one tile.

- A recomp or port is a version of its game, whatever it is called, with its own name on the game's page
  ("Play (Dusklight)"). On Home and in All games the two are one tile, with no switch to split them.
- One game can have many ports, as Quiver's list shows (said the same day), so they must not flood its page. Installed
  ports are versions with a Play row each, by their own names. Those not installed stand behind one row, "Fan ports" with
  their count, which opens a list: each port's name, maker, cover and Install. Home and All games never show more than
  the one tile.
- Open, not to be built yet: a Fan ports shelf in Library where every port always has its own tile, name and cover, its
  page leading with that port. Raised the same day and then doubted, since a game with several ports may complicate it.
  Two ports of one game would be two tiles there and still one on Home.
- Its art is looked up under its own name first, then under the game's. The tile follows the default version
  (`game-versions.md`), so it shows the port's name and cover only when the player makes the port the default.
- Titles alone cannot match the two. A plugin's recomp names its game; for a port the player added by hand, the recomp
  list says which game a known port is, and the player can say so for any other.

Built 2026-12-29 with 601, the shelf left out. What Play shows follows the label a port declares
([601](../issues/ports-stay-apart-from-their-game.md)); one without shows its own name where that is not its game's.

## To build

1. The recomp list: a data file of its own naming each recomp's repository, the game it is and the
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

First step: the program doing 1 to 4 from the command line for one recomp that has a setup file and a
Linux build, then openSU's screens over it.

Order, decided 2026-12-25: the player wants it as a plugin, so the plugin SDK
(`integrations-and-android-as-plugins.md`, 211) is built first and this is one of its first users.

Progress: started 2026-12-26 with what the plugin contract lacked. A plugin that wants a game's file can name
the game: openSU gives it the library's copies one by one, and asks the player when none was right.

The program is written (2026-12-26; a repository of its own named recomps, MIT, not published yet) and does 1 to 4
from the terminal and as a plugin. In a hidden openSU (`tools.plugin_run --recomps`) a made-up recomp was installed
from the library's disc (the European one was refused, the American one taken), played, updated with its save kept,
played again and uninstalled. No developer's recomp has been set up or played: that runs someone else's program and
waits for the player's yes. Crash Bandicoot (Matteo842), the one recomp on the list, has its setup file read, its
newest release found and its disc recognised.

Left in 1 to 4: that real run; the recomp list's releases in the published index, which needs the repository public;
a build to download; the files most other recomps want (folders, console keys, other checks, several games, AppImages),
refused with a reason today.

Survey of 2026-12-25 of 97 public repositories' `recomplauncher.json`:
75 list `inputs`, 68 have a setup step (`prepare`), 90 list `saves`. In 40 the file itself says the ROM
is not needed after setup (`prepare.done` with no `{input:...}` in `start`), so the space flag can mostly
be read, not kept by hand.
