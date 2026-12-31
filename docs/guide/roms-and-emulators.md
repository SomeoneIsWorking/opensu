# ROMs and standalone emulators

## ROM folders

ROMs live in a ROM root with one folder per system (`PS2`, `GameCube`, `Switch`, `PSX CHD`, ...).
openSU finds the roots itself: a folder named `ROM`, `ROMs` or `roms` in the home folder, in
`~/Emulation`, or at the top of a mounted drive. Library's Add a ROM folder tile, or Settings ›
Library › Add a ROM folder, adds one (on Android through the system's folder picker), and Find ROM
folders automatically forgets the added ones; either is read at once, without a restart.
`OPENSU_ROM_ROOTS` overrides the search ([environment.md](environment.md)).
Hidden files (a name starting with `.`, such as macOS `._` files), empty files (names a download
has not filled yet) and compressed images with parts never written (CHD, CSO, RVZ, zip, 7z and the
like that a torrent is still filling, or left unfinished) are never listed as games.

Disc images in CHD and zips carry checksums. openSU reads each such file whole once, in the background while no game runs and
the device is on its charger, and leaves the damaged ones out. Settings › Library names them under ROM folders. No file is
changed or deleted, and a file that was replaced is read again.

A game file directly in a ROM root, with no console folder, is placed by an extension only one
console uses: `.nes`, `.fds`, `.sfc`, `.smc`, `.gb`, `.gbc`, `.gba`, `.z64`, `.n64`, `.v64`,
`.nds`, `.3ds`, `.cci`, `.cxi`, `.gcm`, `.wbfs`, `.wux`, `.wud`, `.wua`, `.nsp`, `.xci`, `.nsz`,
`.xcz`, `.gdi`, `.zar`, `.sms`, `.gen`, `.smd`, `.68k`, `.32x`, `.gg`, `.pce`, `.sgx`, `.ngp`, `.ngc`,
`.ngpc`, `.npc`, `.ws`, `.wsc`, `.a26`, `.a78` and `.lnx`. One whose extension several consoles share (`.iso`, `.chd`, `.cue`,
`.rvz`, `.cso`, `.zip`, ...) is not guessed: it needs a folder named for its console. Adding a
folder says when it holds no games, and how many loose files were left out.

Settings › Library lists each added folder with Remove, which asks first. It only forgets the
folder, one that is no longer on disk included: no file changes and its games leave Library at once.
What belongs to those games stays: Home entries, play history, hidden marks, per-game settings and
emulator picks are kept by the game's path, and saves by the ROM's name, so adding the same folder
again brings it all back. Reset emulator choices and the hidden count include those kept entries
meanwhile. Removing the last added folder leaves no ROM folders, rather than starting the search:
add one, or press Find ROM folders automatically. On Android, removing a folder also gives back the
access the system granted, so adding it again goes through the folder picker.

A system folder holds game files or game folders; in a folder, the base game is started rather than
its updates and DLC. Library has one tile per console, and each console's shelf its games.

![A console's shelf](../screenshots/console-shelf.webp)

A PS4 dump and a Switch game are titled and shown by their own files: a Switch NSP or XCI is read
with the keys Eden uses (`~/.local/share/eden/keys/prod.keys` and `title.keys`), offline; the keys
are only read, never copied, logged or sent.

## The emulator for each game

Libretro cores ([libretro.md](libretro.md)) are always available. Standalone emulators are an
integration, off until added from Library's Add page. Then they are found on PATH, as
AppImages in `~/Applications`, `~/AppImages` or `~/.local/bin`, or as Flatpaks: Dolphin, Cemu,
Eden, Ryujinx, Citron, sudachi, PCSX2, RPCS3, shadPS4, DuckStation, PPSSPP, melonDS, Azahar, mGBA, xemu and Xenia
Canary. On Windows openSU finds and launches the installed ones; on macOS it finds their app
bundles in `/Applications` and `~/Applications` (DuckStation.app and the others, all but Citron,
sudachi, shadPS4 and Xenia Canary) and starts the program inside; on Android it starts an
installed emulator app by intent with the game.

A game whose system has no emulator still appears, and pressing play names the emulator to
install. The Emulator row on a game's Game settings page picks one per game, Settings › Runners › Emulators per console (both
are setting layers, so a console's pick shows on its games as inherited), and Settings › Library ›
Reset emulator choices forgets every game's own pick. `OPENSU_EMULATORS` overrides the command per
system.

## Copying saves between emulators

When an installed emulator keeps a save of a game and another installed one could take it (Switch
emulators; mGBA and the built-in runner for Game Boy, Game Boy Color and Game Boy Advance;
DuckStation and the built-in runner for PlayStation), the game's Game settings page shows Copy saves,
naming them. It opens a card: Copy from lists the
emulators that hold a save of the game, Copy to every other one, each with its newest change and
size, or "No save yet" (A lists them when there is more than one). Copy saves asks, then replaces
the target's saves of that game with the source's: for Switch the save of the emulator user you
play as ([profiles.md](profiles.md#switch-emulators)) and the device save, for other consoles the
game's save file or memory card. A target without one gets it made where that emulator makes it,
for that user. The target's saves are backed up first
under `~/.local/state/opensu/save-backups/profiles/<profile>/<console>/<game>/<emulator>/<time>/`, and Undo copy on the same card puts the newest backup back exactly as it
was and removes what the copy made. The row shows how far a copy or an undo is. Nothing is copied
while either emulator is running: close it first, as the message says.

Eden, Citron and sudachi are read from `~/.local/share/<name>/nand` (Eden's newer
`user/save/account` folders too), Ryujinx from `~/.config/Ryujinx/bis`; an emulator installed as a
Flatpak from the same folders under `~/.var/app/<app id>/`. A game is matched by the title id in
its own file, so it needs the Switch keys above. An emulator that has no user profile yet, or a
Ryujinx that has never made its save index, is started once first.

mGBA's saves are read beside the ROM, or from the folder its settings name; its clock is not
carried to the built-in runner, so a game with a clock starts it from the system's time.
DuckStation's per-game memory card (`~/.local/share/duckstation/memcards/<title>_1.mcd`) is copied
whole; a card of another size is refused.

## Sharing saves through a folder or WebDAV

Settings › System › Profiles and saves shares your games' saves through a place every openSU of yours reaches, beside
the LAN, with the same rules as [shared saves on the LAN](lan.md#shared-saves): taken before a game
starts if newer there, given after it ends, a conflict left for you to pick, the replaced save
backed up first.

- **Share saves**: Off, **A folder** (one Syncthing, Nextcloud or Dropbox already syncs, or a
  mounted share) or **WebDAV** (a Nextcloud, ownCloud or NAS folder's address, user and password;
  HTTPS only).
- **Passphrase**: the saves are sealed with it where they are shared, under `opensu-saves/` there.
  Set the same one on every openSU; one with another passphrase says it cannot open them. A lost
  passphrase cannot be recovered: choose a new folder and set a new one.
- The password and the passphrase are kept in the keyring (or an owner-only file without one),
  never in `settings.json`.

The details page's **Saves** names the folder (by its name) or the WebDAV server (by its host).

## Emulator downloads

Emulators that publish an official AppImage (Cemu, Eden, PCSX2, RPCS3, DuckStation, PPSSPP, Azahar,
mGBA, xemu) download by themselves when you press Play on a ROM that needs one, and the game starts
when the download ends; Cancel on that card stops it. A romset still being checked waits on the same
card. They can also be downloaded from a ROM's details page ("Download <emulator>") or from Settings › Runners ›
Emulators, into `~/.local/share/opensu/emulators/<id>/`. A download is checked against the
release's published SHA-256 and refused on a mismatch; without one, only HTTPS from the project's
own host is accepted and the checksum seen is recorded. Settings › Runners › Emulators also checks for
updates (nothing updates by itself); with some waiting, **See 1 update** opens Downloads › Updates ›
Emulators, which installs them, all at once with Update all. In
Emulators and cores, X (a right click, a long press) on one openSU downloaded removes it; saves stay. openSU links no BIOS, keys or
firmware. An AppImage needs FUSE (`/dev/fuse`, `fusermount`); one built on the older runtime also
needs libfuse2, and openSU names the package to install when it is missing.
Citron and sudachi start only from a copy you installed yourself: Citron's release repository was
taken down on GitHub (2026-11-16, a DMCA notice), and sudachi publishes no AppImage.

Every download, with its progress, is on the Downloads page ([stores.md](stores.md#downloads)).
