# The built-in libretro runner

`opensu-retro` runs one game in a libretro core, in its own window drawn with Vulkan (MoltenVK on
macOS): the built-in emulator openSU launches like any other. It reads every pad without grabbing
it, the keyboard and, on Android, its own touch controls; plays the core's sound at 48 kHz; and
keeps save RAM in `<data>/opensu/saves/profiles/<profile>/<system>/<rom>.srm`, one folder per
player profile, written when it changes and at exit. Saves from before profiles move into the
first profile's folder once, backed up first under `~/.local/state/opensu/save-backups/before-profiles/`.
It and the ROM library are the two parts of openSU that are always on.

![uCity with the crt-royale preset](../screenshots/retro-crt.webp)

## Cores

The built-in emulators are mGBA (Game Boy, Game Boy Color, Game Boy Advance), Gambatte (Game Boy,
Game Boy Color), Snes9x, Mesen, PCSX ReARMed, Beetle PSX HW and SwanStation (PlayStation),
Mupen64Plus-Next and ParaLLEl N64 (Nintendo 64), PPSSPP (PSP), Genesis Plus GX (Master System, Mega
Drive, Sega CD, Game Gear), PicoDrive (the same and 32X), Flycast (Dreamcast), melonDS DS (Nintendo
DS), Azahar (Nintendo 3DS), Dolphin (GameCube, Wii), PCSX2 (PlayStation 2), Beetle PCE (PC Engine,
SuperGrafx), Beetle NeoPop (Neo Geo Pocket), Beetle WonderSwan, Stella (Atari 2600), ProSystem
(Atari 7800), Handy (Atari Lynx), and for Arcade FinalBurn Neo, FB Alpha 2012, MAME 2003-Plus, MAME
2010 and MAME (current).

A console's standalone emulators come first, so turning on standalone emulators does not change what
an installed one runs on. GPU cores (Beetle PSX HW, SwanStation, Mupen64Plus-Next, ParaLLEl N64, Azahar, Dolphin, PCSX2)
draw on the runner's Vulkan device; a core that asks for OpenGL is refused by name.

A core is found in `<data>/opensu/cores/` (openSU's own downloads), then on Linux in
`~/.config/retroarch/cores`, `/usr/lib64/libretro`, `/usr/lib/libretro` and
`/usr/lib/x86_64-linux-gnu/libretro`. A missing core is downloaded from libretro's buildbot from the
game's details page ("Download <core>") or Settings › Runners › Emulators › Emulators and cores: every hop
stays on the buildbot's host and the library is checked against the CRC-32 the buildbot lists.
Check for updates compares the listed CRC-32 with the one recorded; nothing updates by itself, but
for one move: a buildbot core openSU downloaded for an emulator that now comes from openSU's own
build (mGBA) is replaced by that build after the first check that reads it while no game plays.

## Arcade romsets

Each arcade core names its romset listing: FinalBurn Neo's arcade and Neo Geo datafiles, FB Alpha
2012's 0.2.97.29 datafile, MAME 2003-Plus's and MAME 2010's `-listxml`, and current MAME's from
mamedev's latest release
(SHA-256 checked). They are downloaded in the background, shown on the Downloads page, kept under
`<cache>/opensu/romsets/` and fetched again after 30 days. Each arcade zip is matched against every
listing, with its parent's, BIOS's and devices' zips in the same folder counted. A FinalBurn listing
names every BIOS a game could use, so one of them is enough there. A BIOS's own zip (`neogeo.zip`)
serves the games beside it and is not listed as a game. The game runs on
the first matching core installed, else the first matching core is offered for download; with none
it is listed but cannot start, and its details page names the nearest core and the files it lacks.
This works in a folder picked on Android too, where a game's parent and BIOS zips are copied beside
it when it starts. FB Alpha 2012 keeps no `.srm`: a game's settings and high scores are in
`<rom>.nv` in the same folder, and it plays older sets without CPS2 `.key` files.

A set made for an older emulator can run on a newer core too. When its files can be turned into what
that core's listing asks for, the details page reads "Matches FinalBurn Neo (libretro) through
conversion" and the first start builds a new zip under `<cache>/opensu/romsets/converted/`. That takes
a moment once; your own zip is never changed, and the cache keeps up to 2 GiB of rebuilt zips, oldest
dropped first. CPS2 games get their `.key` file written for them.

## BIOS

Settings › Runners › Emulators › BIOS files lists what each libretro core runs on: the files it looks for,
which of them you have in `<data>/opensu/system/`, and whether it has a built-in HLE BIOS
(PCSX ReARMed's PlayStation BIOS is "HLE built in" until you add a file). PCSX2 needs a
PlayStation 2 BIOS image in `<data>/opensu/system/pcsx2/bios/` (any name; it boots the first one it
finds there, and keeps its NVRAM under `<data>/opensu/system/pcsx2/`). Its memory card is one per
game in your profile's saves, `<data>/opensu/saves/profiles/<profile>/ps2/<game>.ps2`; a game you
played before on the shared card `system/pcsx2/memcards/Mcd001.ps2` starts from a copy of it.
Dolphin's `Sys` folder (GameCube fonts, the Wii shared folders, game settings) is downloaded with
the core into `<data>/opensu/system/dolphin-emu/Sys/`, from Dolphin's source at the revision the
core is built from. openSU ships and downloads no BIOS, keys or firmware.

## Picture: video settings and shader presets

Every libretro core's game has, under Video:

- **Visual preset**: None, Auto Console or CRT, one choice that sets the shader, filter, aspect and
  a frame drawn around the picture together (below); Aspect, Filter and Shader preset are hidden
  while one applies.
- **Aspect**: Core, 4:3, Pixel 1:1 or Stretch.
- **Integer scale**: Off, On (whole multiples of the game's pixels) or Overscale (fills and crops).
- **Sampling**: Nearest, Bilinear or Sharp bilinear.
- **Filter**: None, Scanlines, LCD grid or CRT (a port of crt-lottes), drawn on the game's own pixel
  grid.
- **Shader preset**: a RetroArch slang preset, which replaces Sampling and Filter.
- **Bezel**: a PNG of the player's own around the game, from `<data>/opensu/overlays/bezels/` and its
  folders, in place of the visual preset's frame. "Each game's own" in a folder takes the picture
  named like the game's file, as Bezel Project packs name them.
- **Shader resolution** (shown with a preset): Auto (the default) draws the preset at a lower
  resolution, down to half, only while the GPU cannot finish a frame in time, and at full
  resolution again once it can; a PC that keeps up never changes. Full always draws it at the
  screen's resolution, however slow.

The presets come from libretro's slang shader pack (about 54 MB, each shader under its own
licence): Settings › Runners › Emulators › Shader presets, or the question a visual preset asks, downloads it into `<data>/opensu/shaders/slang/`,
checks for a newer build and removes it. The preset picker browses its folders (`crt › crt-royale`,
`pixel-art-scaling › sharp-bilinear-simple`, `bezel › Mega_Bezel` and the rest). The runner builds
presets with librashader, shipped beside it; without it a game with a preset refuses to start and
says why.

### Visual presets

`assets/visual-presets.json` lists them. CRT runs `crt/crt-lottes.slangp` from the shader pack (the
built-in CRT filter while the pack is not downloaded) at 4:3 inside a television on a landscape
screen and inside a curved CRT bezel on a portrait one. Auto Console picks the look of
the game's console:

| Consoles | Look | Without the shader pack |
| --- | --- | --- |
| NES, PlayStation | the console's frame at 4:3, no shader | the same |
| Arcade and the others played on a television | `crt/crt-lottes.slangp`, no frame, the core's own aspect (some arcade games stand upright) | CRT filter |
| Handhelds (Game Boy, Color and Advance, DS, 3DS, PSP, Game Gear, Neo Geo Pocket, WonderSwan, Lynx) | `handheld/zfast-lcd.slangp`, a grid that keeps the picture bright | LCD grid filter |

Neither shaders nor frames are shipped. When a look needs one that is not downloaded, openSU asks
whether to download it, with its size: as the look is chosen, over a running game or in Game
settings, and at the launch of a game that keeps it, before it starts. Download fetches it and the
running game takes the look when it is here; after Not now the filter in the table stands in, launches
ask no more for that part (`declinedLookParts` in `settings.json`), and the Video page says what is
missing. Choosing the look again asks again. Settings › Runners › Emulators downloads and removes both
too (Shader presets, Overlay art).

Each frame image is pinned to a libretro common-overlays commit by URL, size and SHA-256 and kept
as `<data>/opensu/overlays/<id>.png`. The frames are CC BY 4.0; the Visual preset row and the
Overlay art row carry the credit.

The runner letterboxes the frame into the screen above the touch controls, landscape art on a
screen wider than tall and portrait art on a taller one, places the picture inside the art's
picture rect at the preset's aspect and integer scale, and draws the art over it. A picture turned
by Rotate screen has no frame. To check it: `GET /frame.png` from the runner's control port shows
the frame around the game.

## Setting layers

Every per-game setting (video, controls, the core's own options, the emulator pick, frame
generation and resolution) is kept at five levels: all games, Libretro (every game a libretro core
plays), the console, the core and the game. A value resolves game, then core, then console, then
Libretro, then all games, then the default, and every row names the level it comes from. One editor
shows them: Settings › Game settings (Global), Settings › Runners › Emulators (Libretro, Consoles, Built-in
cores), a game's details page (Game
settings), Game settings in the Guide menu over a running game (a panel beside the game, whose
changes reach it at once) and the Game tab of Quick settings. It opens on its categories (Emulator,
Video, Controls, Frame generation, Resolution and upscaling, Core options, Compatibility), each a
page and each only when it has rows; Controls leads with the game's Button mapping, Compatibility
holds each copy's Build and Wine prefix, and Core options opens on the core's own groups. The
details page's Game settings row says what the game changes: "Same as every game", "2 changed:
Shader, Button mapping", or "5 changed: Shader, Frame generation and 3 more". A
setting opens on its value for all games, then the overrides it has (Libretro, the console, the
core, this game), each changed in place and removed by its × (X on a controller), then Add override
for each level that has none; one just removed comes back there with its value. Where another level
decides, the row says which and with what value. X on a setting's row in a game's settings removes
the game's own value without opening it.

![The layered editor over a game](../screenshots/layered-editor.webp)

Each change is saved at once; over a running game, a setting read only when a game starts says
Applies next launch. The settings live in `game-settings.json` in openSU's config folder.

A core's own options (Color Correction on mGBA, the renderer on Mupen64Plus-Next, ...) are settings
of the core's and the game's layers, remembered per core so they can be edited while nothing runs.

## Over a running game

The Guide menu over a libretro core's game adds Save and close, Save state, Load state (one slot,
`<saves>/<rom>.state`) and Reset game, the last two asking first, and Game settings opens the
editor above as a panel beside the game. Close game stops the runner so it writes its save RAM first. A core that crashes is
toasted by name, and a game that fails to load by its reason.

Save and close keeps the game where it is in a resume state of its own
(`<rom>.resume` beside the profile's `.srm`, never your Save state slot; each profile has
its own), writes its save RAM and closes it. It travels with the game's save to paired openSUs and
shared folders, so Play on another machine picks the game up where you left it; a game that keeps
no save of its own resumes only on the machine it was closed on. Starting
the game again puts you back there; the Guide menu then shows "Resumed session" with
the date. The resume
state is used once: it is removed as it loads, on every machine once they next sync, so a game
that crashes later starts from its own save next time. While one is waiting, the game's details page reads "Resumes from <date>" and
offers Start fresh, which throws it away and starts the game from the beginning. A resume state is
not loaded, and the Guide menu says why, when another core wrote it (it is kept for that core),
when the core refuses it, or when the game's save changed since (a copied or synced save is never
undone by it). Close game keeps no resume state.

![The Guide menu over a game](../screenshots/guide-game.webp)

## Two players

On a GBA game's details page, Play linked (2 players) runs two linked GBAs side by side on mGBA
(libretro), each pad its own player. It needs openSU's own build of mGBA, the one Settings › Runners ›
Emulators downloads; an mGBA core from RetroArch or an older buildbot download plays alone until
you update it there. Player 2's save is `<rom>.p2.srm` beside player 1's. Play with
<name> does the same with a paired openSU ([LAN](lan.md)), a cartridge's clock following the emulated
game there rather than your computer's. Game Boy games do not link yet, and single play stays on the
emulator you picked.

## On Android

The runner is a second Activity in a process of its own. Cores come from the buildbot's
`android/latest/<abi>` folder, games in a picked folder are copied into the app's cache before a core
opens them and kept there while the file's size and date hold, up to 4 GiB with the games played
longest ago going first, and the runner draws touch controls that hide when a controller is used and come back at a touch (Touch controls: Dynamic, Always, Never). An arcade game shows its own machine's
panel: an arcade stick, round buttons in the cabinet's number and rows, each named for what it does
in that game when the core says, and small Coin and Start controls, since nothing starts without a
coin. A fighter's punches and kicks show a fist or a foot with L, M or H, punches above kicks. It
sits on the black beside the picture where it fits, reaching over the picture rather than shrinking
below a thumb's size, and hides like the rest when a pad connects. Every other system shows its own
controller, as Touch layout in Game settings says (everywhere, for a system or a game): Auto gives
NES and Game Boy a d-pad with B and A; Game Boy Advance adds L and R; Super Nintendo and DS Y X B A
with L and R; Nintendo 64 its stick, d-pad, A, B, the four C buttons, Z, L and R; PS1, PS2 and PSP
the d-pad, the four symbols and L1 L2 R1 R2, with both sticks and L3 R3 when the game reads them;
GameCube, Switch, Xbox and the newer consoles a full gamepad; Mega Drive, Sega CD and 32X the
6-button Genesis pad; Master System, Game Gear, PC Engine, Neo Geo Pocket and the Ataris two
buttons; WonderSwan the Super Nintendo's. By hand you can pick any of them,
Genesis 3 or 6-button, the plain pad, or a genre: Racing (steer on the left, gas and brake pedals on
the right) or Platformer (big Jump and Action buttons); Shooter is for remote play and shows the
console's own here. A stick on screen is analog: the further
your thumb from its centre, the further it leans. In portrait the controls stand under the picture instead of beside it. Touch controls size in Game settings makes either 75 to 175% of its size, everywhere or
for a system or a game, and changes a running game at once. MAME 2010 is not offered: its Android
build crashes on load, so a set only it matches reads "No arcade core matches this romset". Back, a
pad's Guide or the pause button
brings the shell's Guide menu in front of the paused game; Resume goes back to it.

Settings › Runners › Emulators › Embedded draws the game inside openSU's own window instead, with the core
still in its own process: there is no switch of apps, the card shows the cover and "Starting…" until
the first frame, and a core that crashes leaves the shell up with its toast. It is off by default.

A vertical arcade game starts upright on the landscape screen like everything else, with black beside
it. Rotate screen, the small button beside pause or the row in the Guide, stands the device in portrait
for it, and pressing it again goes back; the screen no longer follows the sensor after that. The choice
is kept for that game, and Rotate screen in Game settings shows it. On a desktop the same button, row or
F9 turns the picture a quarter for a rotated monitor or cabinet.
