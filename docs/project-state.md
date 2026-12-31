# Project state

## Comparison baseline

The baseline is what this machine does today with no openSU installed: Steam's
own Big Picture (`steam -gamepadui`) launched under Gamescope, switched to by
hand from a Fedora KDE Plasma session. That UI lists Steam only. Epic needs
Legendary or Heroic in a separate window, GOG needs Heroic (or gogdl and a script), and emulators and
ROMs have no home at all.

Visible deltas from the baseline:

- Frame generation for the game in front, off by default: adaptive to the screen with up to
  2, 3 or 4 frames for each real one, or Custom fixed ratios or adaptive to a target (or the display's refresh), set per game, per
  console, per core or globally in the layered settings editor, generated inside openSU's Gamescope
  on Linux, and outside it by the built-in runner for its own games (S041). It needs the player's
  own Lossless Scaling from Steam (its `Lossless.dll`, read in place); Big Picture has nothing like
  it.
- Only ROMs and the libretro runner are on out of the box; Steam, Epic, GOG, standalone emulators
  and plugins are each opted into, from Library's Add page, each through its wizard, and removed from its
  tile's menu or its own settings page (S039). Steam comes through fumarole (no Steam client; signed in by QR
  code or this PC's Steam login) or the Steam client.
  Steam Big Picture has no such choice. Steam can be the player's own desktop Steam (Normal),
  openSU's own (Managed), or openSU's own in a sandbox that sees only openSU's virtual pads
  (Isolated); the login session offers Managed and Isolated.
- Epic games (Legendary) and the player's GOG library (openSU's own sign-in) sit in the
  same grid as Steam; emulator ROMs sit behind one tile per console in the Library section, and
  each store behind a tile of its own there; Library holds no game tiles, and ends in one Add
  tile listing the integrations not added and what adds games.
- A dock (Home, Library) switches sections with L1/R1; Library is one grid.
- The dock's Home and Library icons are openSU's own
  drawings, a house and a controller, shipped as SVG, not iiSU's nav drawables.
- Each launcher's state is a small logo with a status dot, inline in the top-right status pill
  with the clock and battery (a divider between them), where iiSU has its notification bell (openSU
  has no notifications, so the bell and its R2 glyph are gone). iiSU's pill is the bell column then
  `clock | NN% battery`; the launchers take the bell's column, drawn by the one status pill
  painter, without a circle of their own. A badge is a pointer target: hover lights it, a click
  selects that store's tile in Library.
- While a finger or mouse gave the latest input the shell shows a
  Back button before the trail and a Menu button before the status pill, and its hints become
  48 dp buttons; iiSU has neither button and keeps its prompts as they are (S048).
- A shelf with fewer items than a screen holds takes only the rows it
  needs (`HomeLayout`, any platform), so a few tiles spread across the screen; iiSU keeps its rows
  and stacks them in the first columns. Cell size still follows the configured rows.
- Home draws no blank placeholder cells; iiSU's `ou4.q` fills at least
  four pages with them, which on a fresh start made Home three rows of grey tiles. A grid holds
  only its items (one cell when it has none), and a Home with nothing on it holds Library's add
  tiles (`library::homeShelf`, from `app::LibraryAdditions`) once no store is still loading its
  first listing. Checked 2026-11-04 in a hidden run on scratch XDG dirs: the fresh Home showed Add
  a game, Add a ROM folder and the Set up tiles; Add a ROM folder from Home added a folder with one
  ROM, and once that ROM was added to Home the add tiles left Home and stayed in Library.
- The status pill is sized to what it shows (launcher column, the measured
  `clock | NN% battery` row, padding at each end), not iiSU's fixed width, so a PC without a
  battery gets a pill that fits its clock. It stays right-aligned.
- The top row is one band, `TopBarMetrics::rowTop`/`rowHeight`
  (8 + `hs7.c`, `hs7.d`), and `TopBarLayout` places it. The status pill, the title pill, the trail
  and the touch buttons all fill it, so they share one height and centre line; iiSU pins the status
  pill to the row's top, `hs7.c` above its title pill. A touch button's circle is the row's height
  and its hit stays the 52 dp finger's room around it, which the trail keeps clear of.
- The battery icon is filled to the exact percentage, not iiSU's five drawables,
  and charging keeps the level under the bolt.
- A details page replaces the direct launch: A (Enter, left click) on a game opens it, as do Y and
  the context menu's Details. It is a toolkit screen (`app/details_screen`): the cover, title,
  store or system badge, installed state, last played and play time beside Play or Install and
  rows for Hide or Show, Update (an installed store game its store has a newer build of, S036),
  Game settings, More (Uninstall of an installed store game, asked first in a dialog) and Back,
  each a pointer target (the Install flow is the launch panel's). A game with a cover and a wide
  picture (Steam's library hero) shows the wide one cropped across the whole page at 14% over the
  ground (`ui::PictureBackdrop`, `GameDetails::hero`), as the old page did. A ROM's page names its emulator and
  whether it is installed, and a button steps through the emulators for its system; the pick is
  kept per game in `game-settings.json` (S040). iiSU launches on A with no page (launch.md 3,
  `handleRomActivated`) and only shows game details on a dual-display device's second screen
  (`n42.a`, screens.md 3.6); it has no per-game emulator choice (a console's command template picks
  the emulator). openSU also keeps an emulator per system, and a ROM page whose emulator is
  missing offers "Download <emulator>" for one with an official AppImage, with progress, and Play
  works on the same page once it is in. iiSU installs no emulators. The size on disk is not shown because no store source records it.
- A game on a built-in core has Aspect (core, 4:3, pixel 1:1, stretch), Integer scale (off, on,
  overscale), Sampling (nearest, bilinear, sharp-bilinear) and Filter (none, scanlines, LCD grid,
  CRT) or a slang Shader preset from libretro's pack (downloaded in Settings › Runners › Emulators, run by
  librashader; it replaces Sampling and Filter), or a Visual preset (CRT, or Auto Console's look of
  the game's console) that sets them with a frame drawn around the picture, kept per game, per core, per console, for every
  built-in core's game (Libretro) and globally, each value showing where it comes from as a chip,
  set in one layered editor that opens on its categories, whose rows each open a sheet with the value
  for all games and an added override per level (Libretro, its console, its core, the game), each
  removed by its ×, from Settings › Runners › Emulators, the
  details page and the quick menu while the game runs, where each change shows at once; a core's own options are kept per core and per game the same way (S040). iiSU has no video settings for its
  emulators.
- Folders of the player's own in Library, before the stores: each with an icon from openSU's
  own set, nested inside one another, a game in as many as the player puts it in, from the tile's
  menu (Add to folder…, Go to folder…). Big Picture's collections do not nest or take an icon.
- Favourites and any folder as a tab on the dock after Home and Library, drawn with its folder's
  icon and reached with LB/RB; Favourites holds Steam's favourites and the player's own picks.
  iiSU's dock has only its fixed sections.
- A breadcrumb trail in the top bar's start (`Library > GOG > Search "had" > Installed on this device > <game>`)
  names where the player is; each place in it is a pointer target that goes back to that level.
  iiSU names no place.
- The dock stays shown on Library by default: iiSU hides it there 1.2 s after L1/R1
  (`persistentNavBarOnPlatforms` false), which left a mouse or keyboard player no visible way back
  to Home. Settings and Filter and layout have iiSU's "Pin navigation bar" option (here "on Library"),
  default on, kept in `settings.json` as `pinLibraryDock`; off gives iiSU's behaviour.
- Library tools, openSU's own (iiSU has none of the filters or the sort). Global Search is iiSU's
  panel (S, Ctrl+F, `/`, the bottom-left corner's Search prompt, or Search in the Guide menu off a game): case- and accent-insensitive substring on the
  title, prefix matches first, narrowing as typed. It is a toolkit card: the Search field, the
  results as rows under it (Start or Enter goes to them, A opens one); a keyboard types straight
  into the field, a pad gets the on-screen keyboard docked along the bottom fifth with the card
  above it (compact daisy wheel by default, regular grid in Settings › Devices › Controllers › Keyboard; `docs/design/on-screen-keyboard.md`); inside openSU's Gamescope the same keyboard types into the game in front through Gamescope's input emulation, opened from the Guide menu's Keyboard or Guide + X. The START options (Home and Library) add a sort (recently played,
  name, store) and the filters (`library::GameFilter`: where installed, store or console, tag, favourites, hidden games), which
  a folder can be filled by as well; the sort and the filters are kept in `settings.json`, the search and the hidden filter are
  not. That one list of filters is built and waits for the user to try it (plan 640).
  Hide/Unhide is in the context menu (Select on a pad; Tab, the Menu key or Shift+F10 on a keyboard;
  right click on a tile) and on the details page,
  with Launch or Install and Details; hidden games leave Home, Library, folders and
  search except under the hidden filter. The last-played time of an Epic, GOG or ROM launch is
  recorded by openSU. Library's icon size is iiSU's slider (levels 1 to 20, default 9) in the
  options for all three layouts. START also opens the options on Home now, and Y opens the
  details page.
- Home's rule is one function (`library::homeShelf`): every console with a ROM the player did not
  take off, in Library's order, then the installed store titles the player did not take off and
  every game the player added (a ROM, a title not installed, a LAN game), in the library's sort;
  hidden games stay off.
  Add to Home and Remove from Home are in a game's or console's menu and on the details page, kept
  in `settings.json` `home` only while they differ from the default; Settings › Library says what
  Home shows. Checked 2026-11-04 in hidden runs on the real library with pad and mouse (a ROM and
  Game Boy added, Game Boy opening its ROMs from Home, an installed game removed and added back,
  the choices read back after a restart); touch is not injected by the control channel, so a
  finger was not driven.
- The corner prompts name only what works: Back inside a folder, Options (the context menu, whose
  key cap is Tab with the keyboard last used) with a tile focused, Details (A) on a game or Select
  on a folder, Menu on Library, Back and the focused row's action on the details page. iiSU shows them all always.
- The title pill names the focused tile on Home too; iiSU shows it only inside sections.
- A signed-out GOG or Epic tile asks how to sign in when there is a sign-in to copy (Heroic's here, a
  paired openSU's), else opens the store's page: in openSU's browser on its stage, in the default
  browser elsewhere. The copies are tested with stand-ins, not shown with an account (365).
- No store client window is ever opened to reach a game.
- Settings screen (START options, last row "Settings"): iiSU's categories-beside-rows structure,
  drawn with openSU's own `gpu2d::ui` toolkit (focus ring, eased screen stack, hint bar of the
  focused control, a confirm dialog before anything is thrown away) instead of iiSU's dialog. Categories
  Appearance, Library, Integrations, Emulators, Steam libraries, Audio, Controls, Guide chords,
  Install folders, Artwork, Wine, Plugins, About (Steam libraries, Wine and Plugins with their
  integration on). iiSU's Performance and Updates sections have no counterpart; Emulators (download, update, remove official
  AppImages, emulator per system), Steam libraries, Guide chords and Plugins are openSU's own.
- Pad chords: iiSU has three fixed single-button shortcuts and fixed L2/R2 overlays; openSU lets
  any button be held for a chord (Guide + A quick menu, Guide + Up/Down/Left volume, game actions on
  Settings › Devices › Controllers › Guide chords, set on the button mapping's card), keeps a chord's buttons from the game, and still passes a quick tap of
  the held button to it. Holding the button half a second lists its chords (iiSU has no hold;
  SteamOS's held STEAM button is the model), over a game without taking its input.
- Button mappings: iiSU has only a global Swap A/B and X/Y; openSU maps every pad button and adds
  game chords, globally, per emulator (shared by its games) and per game, edited from a game's
  details page (Controls) and Settings › Devices › Controllers, with a Steam Input switch that hands a game's
  controls to Steam.
- Switch games show the play time Eden recorded (the bundled Eden plugin), with no launch from
  openSU needed; iiSU shows no emulator play time.
- No volume overlay in iiSU (its main activity hands the volume keys to Android); openSU draws its
  own pill on every volume change. No display-scale setting in iiSU (it follows the Android
  density); openSU follows the display's scale as well (the desktop's, Android's density, else the
  recommended one for the screen) and has "Interface size", 70 to 150 percent, on top.
- iiSU stands in landscape only; on Android openSU can rest in portrait (Guide › Screen), its pages
  laying out for a tall screen, and a wide game stands at the top with the touch controls under it.
  Seen in 720x1560 hidden renders; not yet on a phone.
- The grid is ours, so layout, tile sizes and page count are ours.
- With a SteamGridDB key, a cover Home's square tiles would crop is replaced by SteamGridDB's
  square one, and a game's details offer "Choose artwork" (SteamGridDB's covers); iiSU has neither.
  A guest takes both for a host's game: Choose artwork and Match a different game work there, the
  host lists with its own key and keeps the pick, and the cover changes on every openSU. Shown
  with two hidden openSUs and a stand-in SteamGridDB; not yet on the tablet against the real one.
- A Library tile, Giveaways, lists the stores' free-to-keep games; iiSU has none.
- Steam's Big Picture does not open inside openSU's session: Guide in the shell never reaches
  Steam, and Big Picture opened any other way is closed and the shell put back in front.
- Shipped as a Linux x86_64 AppImage with the Gamescope fork inside, a Windows x64 per-user
  installer (S046), or built from source; an Android APK (arm64-v8a, x86_64) runs the shell and
  plays ROMs from folders picked through Android's folder picker on the built-in cores, with touch controls in the runner (hidden at a controller's press, back at a touch; Touch controls: Dynamic, Always, Never) and the shell's Guide menu over the running game (S042), and plays a paired PC's games by remote play (S052). A macOS (Apple silicon) app is built, signed ad hoc, as a launcher (S047). On each of them openSU has no: Gamescope (nested session, login session, FSR,
  frame generation, Alt+F4 handling); Managed or Isolated Steam (Steam is the player's own, Normal);
  virtual pads remapping another program's input; the Power, Bluetooth and brightness tabs. Windows
  runs a store's Windows builds itself, Linux and macOS under Wine (macOS's from
  geproton-mac: a GE-Proton Wine under Rosetta 2, or the arm64 Wine on macOS 26.4 or later, downloaded and
  kept up to date on the line the player's games run on; the arm64 line's downloads not yet run on a Mac). Android has Steam through its own fumarole (GitHub's APK only) and no Epic, GOG or sign-in
  extension. On macOS a launched game's group is a process group, which a process that calls
  `setsid` leaves (a scope or a job keeps it).

## Current focus

S004 — a game's picture in openSU's window on the Fedora desktop: the problems reported there on 2026-12-22 whose
fixes are still to be seen in the running product (issues 268, 394, 395, 396, 401). After it, the plans asked for the
same day: 397, 402, 398, 400, 393.

## User decisions

- 2026-12-14, on the Mac: no PyroWave in the build, then and the same for
  Fedora. The Mac's openSU is packaged with `tools.package macos --pyrowave off`, Fedora's built
  and installed with `tools.check ... --pyrowave off` (`docs/guide/building.md`).

## Capability inventory

| ID | Capability or outcome | State | Factual dependency | Goals |
| --- | --- | --- | --- | --- |
| S001 | Library model and catalog aggregate over every source | verified | — | G001 |
| S002 | Steam library source: manifests, install state, artwork, playtime, favourites | verified | — | G001 |
| S003 | Gamepad input from evdev, hot-plugged, with held-direction repeat | partial | — | G003 |
| S004 | Launch handoff into a running game, with the shell returning | partial | S002 | G001, G003 |
| S005 | Home grid: Standard (scrolling), Pages, Dense, List with details and Covers layouts (plan 294), top bar, prompts | partial | S001 | G002 |
| S012 | Loopback control channel: state, injected input, frame capture | verified | S001 | G003 |
| S006 | Epic source via Legendary: owned titles (`list --json`), install state (`list-installed --json`) | verified | — | G001 |
| S007 | GOG source: openSU's own sign-in, token, owned-games listing, installs by itself (Linux builds through gogdl) | partial | S018 | G001 |
| S018 | Store sign-in from the player's browser via the opensu-signin extension (GOG, Epic) | partial | S012 | G001 |
| S008 | ROM source with per-system emulator launch, found without configuration | verified | — | G001 |
| S009 | Haptic rumble | partial | S003 | G003 |
| S010 | Own login session entry on Gamescope | partial | S013 | G004 |
| S013 | openSU runs in a nested Gamescope inside KDE at the output's resolution (replaced 2026-12-03 by a plain desktop window with games on a headless stage, `docs/plans/shell-outside-gamescope.md`) | partial | S004 | G004 |
| S014 | Alt+F4 closes the game in nested mode while Alt+Tab stays with KDE | partial | S013 | G004 |
| S015 | Shell owns every instance it starts and can force-close it from the pad | partial | S004 | G003 |
| S017 | Per-game render resolution with Gamescope FSR upscaling, Deck-style | partial | S013 | G004 |
| S016 | Steam client started and owned by openSU, with its state in the top bar | partial | S015 | G003, G004 |
| S011 | Steam's own components kept out of the game grid | partial | S002 | G001 |
| S019 | openSU's own UI sounds on focus, panels, menus, launches and section changes | verified | S005 | G002 |
| S020 | Settings screen with every user-meaningful preference, mouse, keyboard and pad | partial | S005 | G002 |
| S021 | Install folders: one default plus Steam, Epic and GOG overrides from one resolver | partial | S020 | G001 |
| S022 | PC volume and mute, volume overlay, remappable shortcut chords (game actions, Guide chords page, chords kept from the game), interface scale | partial | S020 | G002, G003 |
| S023 | Guide menu (places, the running game's actions, volume, mute, brightness and interface size, Power) over the home screen and a running game, on the `gpu2d::ui` toolkit | partial | S020 | G002, G003 |
| S024 | Settings pages for what is connected: Wi-Fi, Bluetooth, Controllers, Display, Audio, Paired devices (`docs/plans/devices-in-settings.md`), on the `gpu2d::ui` toolkit | partial | S023 | G002, G003 |
| S025 | Guide + A opens the Guide menu on Volume, over the home screen and a running game | partial | S024 | G002, G003 |
| S026 | Emulator catalog, official AppImage download, update and removal, emulator per system | partial | S008, S020 | G001 |
| S027 | Steam libraries page: list, add, make default, remove an empty library | partial | S020, S016 | G001 |
| S028 | Plugins, listed together in Settings › System › Plugins: sandboxed Lua plugins (API v1: play-time sources, emulator game lists; bundled Eden play time) and program plugins, whose games openSU lists, installs, starts and uninstalls (`docs/design/plugin-programs.md`; Linux) | partial | S008, S020 | G001 |
| S029 | CI: pinned sources, Clang build, clang-tidy, clang-format, ruff, ctest on each release tag and on demand; local gates before every commit | partial | — | — |
| S030 | Linux AppImage release, signed, tested on clean Fedora 44 and Ubuntu 24.04 | partial | S029 | G004 |
| S031 | Built-in emulators: libretro cores found or downloaded from the buildbot, updated, removed, started on `opensu-retro`; an arcade zip's core picked by its romset; a core's pinned system files with it (Dolphin's `Sys` at its core's commit, `docs/design/libretro.md` System files); LRPS2's memory card per game in the profile's saves, one of the game's save slots, so sharing and backups carry it | partial | S026 | G001 |
| S032 | `opensu-retro`: a libretro core run in its own SDL window drawn with Vulkan, pads, keyboard, sound, save RAM, save states and reset from the Guide menu, Save and close with the resume on the next start (its own `.resume` state, loaded once for the core and save RAM it was taken with, carried with that save by Copy saves and every sync target, Start fresh on the details page; shown in hidden runs on a frame-counting Game Boy test ROM, across two machines over a linked profile), crash and load-failure toasts, GPU cores on the runner's Vulkan device; a hidden shell's game in its headless Gamescope runs `--silent`, on Gamescope's surface with no sound device and no pads (Gamescope's screenshot shows it) | partial | S003 | G001 |
| S033 | Button mappings per game and per emulator (shared by its games), with game chords (`docs/issues/per-game-button-mappings.md`) | partial | S003, S022 | G003 |
| S034 | Holding a chord modifier shows its chords, over a game too (`docs/issues/chord-hold-overlay.md`) | partial | S022 | G003 |
| S035 | Downloads page: Steam queue, store installs and emulator downloads with progress and cancel (`docs/issues/downloads-page.md`) | partial | S016, S026 | G001 |
| S036 | Game updates for Steam, Epic and GOG (`docs/issues/game-updates.md`) | partial | S035 | G001 |
| S037 | Uninstalling Steam, Epic and GOG games (`docs/issues/uninstall-games.md`) | partial | S006, S007, S016 | G001 |
| S038 | Windows GOG and Epic games in one shared Wine prefix (own prefix per game on request), Automatic runner (openSU's GE-Proton kept up to date through umu-launcher, else Steam's Proton, system Wine; no waits), runner setting with per-game pins and the runtimes list, Steam left to Steam (`docs/issues/windows-games-wine-prefix.md`, `docs/issues/ge-proton-default.md`) | partial | S006, S007, S020 | G001 |
| S040 | Video settings for built-in cores (aspect, integer scale, sampling, filter, slang shader preset, shader resolution: Auto lowers a preset's resolution only while the GPU misses the frame budget, `docs/plans/shader-resolution.md`) and the core's own options in setting layers per game, core, console and Global, declared once in `settings::Schema` and edited in one layered editor (Settings › Game settings for Global, Settings › Runners › Emulators, details, the quick menu's panel over the game, live), with the emulator pick in the same layers (`docs/issues/retro-shaders-overlays.md`) | partial | S031, S032 | G001 |
| S039 | Opt-in integrations (Steam, Epic, GOG, standalone emulators, Lua plugins), all off on a fresh start with a Set up tile each in Library; Steam Off, Normal, Managed or Isolated with a controller choice (`docs/issues/integrations-opt-in.md`) | partial | S016, S020 | G001, G004 |
| S042 | Platform seams: every Linux-only concept behind one owner with a per-OS backend picked in CMake (process launching, pads, the shell over a game, Steam modes, user directories, buildbot folder, library loading, battery), Linux unchanged (`docs/issues/cross-platform-releases.md` step 1) | partial | — | G005 |
| S041 | Adaptive frame generation for the focused game inside openSU's Gamescope, own MIT generator (`docs/issues/adaptive-lsfg-vk.md`): generator and pacing verified headless; openSU's `framegen.*` layered settings (presets, Custom details) and the atoms for the game in front verified with a ROM game in the headless fork and with a GOG game (Absolute Drift, 4K) in the nested (Wayland) backend on the player's own setup, every preset and Custom row, live changes and Off, Global and game layers; the DRM backend not run; outside Gamescope the built-in runner runs Lossless on the core's frames scaled up 4x nearest, adaptive (Super Metroid Europe 50 to 60 shown, 706 generated, 0 dropped), the shell giving it the DLL; not yet on Android or Windows | partial | S013 | G004 |
| S043 | SteamGridDB: the API key through Steam's browser or typed in, kept in the keyring or a 0600 file; covers fitted to Home's square tiles; "Choose artwork" per game (connected on the player's account, key in the keyring, fitting (games with no art included), the picker and Disconnect's dialog checked on the real library; not checked in a shown session or Normal mode; `docs/issues/steamgriddb.md`) | partial | S002, S020 | G001, G002 |
| S044 | Giveaways: free-to-keep offers from Epic, GOG and Steam read in the background, a Library tile opening a toolkit screen with art, store, ends-in and Owned, details with Claim (store page; Steam's in Big Picture when openSU's Steam runs) (`docs/issues/giveaways.md`) | partial | S002, S007, S043 | G001 |
| S045 | The player's own games: Add a game picks a Linux program, script, AppImage, Windows `.exe` or shortcut, identifies it (title, platform, Steam app and cover) for the player to confirm; Steam shortcuts and Lutris games imported read only, picked from a list, a Lutris game kept whole so it needs nothing of Lutris (`docs/plans/lutris-games-are-opensus-own.md`); Add a game folder keeps a folder of shortcuts or games in step with the library; Match a different game, Rename, Change file, Remove from library (`docs/issues/own-games.md`) | partial | S004, S038 | G001 |
| S046 | Windows release: clang-cl build with vcpkg, Job Object launches, Win32 process table and game windows, the shell minimized under a game and raised for the Guide, Steam from the registry and `steam://`, native GOG and Epic builds, controller batteries through SDL, librashader `.dll`, per-user Inno Setup installer, `windows` CI and release jobs (`docs/issues/cross-platform-releases.md` step 2) | partial | S042 | G005 |
| S047 | macOS release: Homebrew LLVM build with vcpkg, process-group launches, libproc process table, game windows from the window server, the shell minimized under a game and raised for the Guide, Steam from Application Support and `steam://`, GOG and Epic Mac builds, `apple/osx/arm64` cores, librashader `.dylib`, MoltenVK through portability enumeration, ad-hoc signed `openSU.app` zip, `macos` CI and release jobs (`docs/issues/cross-platform-releases.md` step 3); Mac work abandoned (the user, 2026-12-10, Fedora) | partial | S042 | G005 |
| S049 | A game's saves per emulator (`library::saves`: Switch's yuzu, Eden's newer, Ryubing's and Kenji-NX's layouts, Flatpak folders, the runner's `.srm`, state and LRPS2's `.ps2` card, mGBA's `.sav`, DuckStation's cards) and Copy saves between installed emulators of a game from the details page (Switch emulators; mGBA and the runner for GB/GBC/GBA; DuckStation and the runner for PS1, converted where the formats differ), into a save the target lacks too, off the frame, refused while either runs, backed up first and undoable (`docs/plans/save-transfer.md`, `docs/plans/cloud-saves.md` step 1) | partial | S008, S026 | G001 |
| S048 | Touch UI: tap, drag, fling and long press through gpu2d's navigator; while a finger or mouse leads, a top-bar Back and Menu button, every hint a 48 dp button, the corner prompts side by side and tappable, scroll bars; the system's Back as B (`docs/issues/cross-platform-releases.md`) | partial | S042 | G002, G005 |
| S050 | LAN step 1: `_opensu._tcp` announced and found over Avahi (Linux), NSD (Android), Bonjour's dns_sd (macOS) and windns (Windows 10 version 1809 and newer), a name clash renaming the service instance (Windows' instance carries the id's start, as its DNS client reports no clash) while the peer stays its id, pairing with a six-digit code on both screens and a per-peer secret in the secret store, signed requests with ChaCha20-Poly1305-sealed bodies on a LAN listener of its own, each paired openSU's installed games and covers as a Library launcher, Remove revoking both sides; shown with three hidden openSUs on one machine over real mDNS, and on macOS and Windows CI runners by `lan_discovery`, two nodes of one name pairing and listing games through mDNSResponder and Windows' DNS client; a hidden openSU on this PC and a Huawei tablet found and paired each other over Wi-Fi (`docs/design/lan.md`, `docs/plans/lan-remote-play.md`) | partial | S001 | G001 |
| S051 | LAN save sharing: a per-peer Share saves switch (off by default), a game's saves keyed by `SaveKey` pulled before it starts and pushed after it ends, a version record per game (`save-sync.json`), a conflict left for the player to pick on the details page with both dates and sizes, every replaced save backed up through `SaveCopier`, refused while the emulator runs; shown with two hidden openSUs on one machine over real mDNS on a Game Boy test ROM on the built-in runner, a socket dump of the LAN port holding no save bytes; not yet between two machines, not with a Switch emulator, not to the Windows VM (`docs/design/lan.md#shared-saves`, `docs/plans/cloud-saves.md` step 2) | partial | S049, S050 | G001 |
| S052 | LAN remote play (Linux both ways, Windows as a guest with PyroWave only, macOS with PyroWave or VideoToolbox, Android as a guest on hardware decoders): a paired guest asks the host over `/lan/play`, the host launches the game through its own launch path inside its Gamescope, captures Gamescope's PipeWire stream and the game's own null sink, sends PyroWave video and Opus audio over UDP sealed per packet with per-session HKDF keys and replay rejection, and plays the guest's pad (uinput), keys and pointer (XTest) into the game; the guest shows it letterboxed, Guide opens its own menu with End remote play; shown with two hidden openSUs on one machine over real Avahi on a Game Boy test ROM in a headless Gamescope: host and guest frames compared by number, A held on the guest blacking the host's screen, audio packets with none lost; step 3: HEVC/H.264 through VA-API when the link cannot carry PyroWave, picked from an opening probe and the guest's reports and switched back when a re-probe passes, coded in a process of its own so that a hung encoder costs the stream its codec and not openSU (`docs/issues/ally-host-vcn-hang.md`), shown under a 60 Mbit/s guest link cap on a full-screen moving ROM; analogue triggers, mouse buttons held, the wheel and the guest's game mapping on the host's pad shown on the host's evdev and Xwayland; between two machines: this PC to a ROG Ally (Linux guest, Wi-Fi) on the scrolling NES ROM with openSU's frame generation at 30 real and 60 shown a second, none dropped (`docs/plans/remote-frame-generation.md`); this PC to a Huawei tablet (Kirin T90A) over 2.4 GHz Wi-Fi on a GBA test ROM, HEVC through OMX.hisi at 1280x720, about 50 pictures a second decoded and 40 presented, capture to submit 38 ms p50 and 70 ms p95, the tablet's on-screen pad reaching the host, Guide as an overlay over the stream, sound playing; the link's own loss drives the rate to its floor (`docs/issues/stream-over-lossy-wifi.md`), not played with a real game there; hosting Linux only (Gamescope's PipeWire capture, a PipeWire sink, uinput, XTest; `stream::hostingMissing` keeps it out of the UI elsewhere), a macOS or Windows guest built and its PyroWave decoder checked on a frame coded on Linux in CI but not yet played against a host, no hardware codecs in the AppImage, hardware pictures kept on the GPU only with the SDL fork (not in the AppImage) (`docs/design/lan.md#remote-play`, `docs/plans/lan-remote-play.md` steps 2–3) | partial | S050 | G001 |
| S053 | LAN ROM import: a paired host's ROMs by console with sizes and the BIOS files the runner here lacks (Settings › Network › LAN › ROMs on <host>, or Library's Import from a PC on your network tile), games or a whole console imported in sealed 2 MiB chunks into resumable parts, each file's SHA-256 checked, placed through `RomTree` into the first writable ROM folder (asked for when there is none; on Android the picked folder), the catalog reloaded as each arrives; the host serves only files it lists (`..` and unlisted paths 403); Android discovery through NSD; shown with two hidden openSUs on one machine over Avahi (import, play, resume after the host was killed, refused paths) and a Huawei tablet importing from this PC and playing the game; not an Android host for picked folders (`docs/design/lan.md#rom-import`, `docs/plans/lan-rom-import.md`) | partial | S050, S008 | G001 |
| S054 | Shared saves through a folder or WebDAV (Settings › System › Profiles and saves): the one engine `save_sync` for every target, the LAN's peers one group, a share another; each game's status and bundle sealed with ChaCha20-Poly1305 under the scrypt of the player's passphrase, its salt and check in `opensu-saves/key.json`; passphrase and WebDAV password in the secret store; shown with two hidden openSUs at once on one scratch folder and on a stand-in WebDAV server, a pull before launch loaded by the core, a conflict picked, another passphrase refused; not against a real Nextcloud or NAS, not between two machines (`docs/plans/cloud-saves.md` step 3) | partial | S051 | G001 |
| S055 | Epic cloud saves through legendary: before launch and after exit, the newest cloud manifest (`list-saves`) and the save folder's hash against `epic-saves.json` under the shared rule, `sync-saves --force-download` (folder backed up first) or `--force-upload`, a conflict picked on the details page; shown with two hidden openSUs and a stand-in `legendary` sharing one scratch cloud; not run against Epic; GOG cloud saves not built (`docs/plans/cloud-saves.md` step 3) | partial | S054 | G001 |
| S056 | Player profiles: saves per profile (the runner's folder, Copy saves, backups, the sync record), the active one picked from the Guide and at start once there are two, a Switch emulator's user per profile, LAN profiles copied with the owner's question and linked so only linked profiles' saves sync, remote play as the linked or first profile, the share per profile (`docs/plans/player-profiles.md`; built: profiles and per-profile saves with the migration, Settings › System › Profiles and saves, the Guide's Profile row and the picker at start, LAN copies with the owner's question, links and linked-only sync, a Switch emulator's user per profile for Copy saves and sync, remote play as the linked or first profile, steps 2 to 6; a Switch emulator still launches as its own current user, and the picker at start is not shown in a hidden run) | partial | S049, S051, S054 | G001 |
| S058 | Link play on `opensu-retro`: mGBA (built-in), the `SomeoneIsWorking/mgba` fork downloaded from its pinned release (`"links": ["gba"]`), split screen with `--players`, Play linked and Play with <paired openSU> on the details page over `/lan/netplay`, which refuses a differing core revision, BIOS or core option and gives a clock cartridge the asker's time; GBA only (`docs/plans/mgba-netplay.md`) | partial | S032, S052 | G001 |
| S059 | Play online by code with no server (`src/online/`, `docs/design/online.md`): Play online gives a code, Settings › Network › Play online joins, a reply code only when needed, UPnP or NAT-PMP with a short lease, a plain failure naming Tailscale; any built-in core, rollback where the core can and lockstep otherwise, one console on each machine; Settings › Network › Play online's ZeroTier switch turns the embedded node off and on (`onlineZeroTier`), read each time Play online opens, a node already started kept until openSU closes; shown across simulated NATs, not across two real networks (`docs/plans/wan-netplay.md`) | partial | S058 | G001 |
| S057 | Remote play together: up to four paired guests in one host's game, a stream, pad and game port each, one encode per codec in use, one sound encode, a guest asking to join with the host's question; shown with two hidden guests on one host in a headless Gamescope on a two-player NES ROM in the built-in runner: frames matching by number, each guest lighting its own half through its own pad, one guest capped onto HEVC while the other stays on PyroWave, one leaving without moving the other; Play of a game its host plays asks here first, Join (always a seat of its own) or Continue here (`docs/plans/join-is-its-own-choice.md`, not shown with three devices); invitations, Guide › Players with Kick and a game the host plays itself shown in frames; Continue here on a linked device: the seat's pad, port and runner stay while the stream moves, the host's own seat lent, a dropped guest's seat held 120 s, shown with two hidden guests of one linked profile (`docs/plans/remote-play-together.md`; not between two machines) | partial | S052 | G001 |
| S060 | The Guide over the game (`docs/design/libretro.md`): a panel over the live picture on Linux in Gamescope and Android, by the compositor. The Android tablet showed the clock ticking beside the panel, one Activity launch each way, 59.7 frames/s with the Guide open or shut, and Library still one opaque layer at 16.7 ms. macOS is the same route, seen only in CI; Windows draws the runner's last frame as a backdrop, its window having no alpha on every GPU | partial | S042 | G005 |
| S061 | Visual presets for built-in cores (`docs/guide/libretro.md#visual-presets`): Visual preset None / Auto Console / CRT in the setting layers; CRT is crt-lottes from the shader pack (the built-in CRT filter without it) inside a television (landscape) or a CRT bezel (portrait), Auto Console the console's own look (the NES and PlayStation frames, crt-lottes for arcade and television consoles, zfast-lcd for handhelds, the built-in CRT and LCD grid filters without the pack); openSU asks before the shader pack or a frame downloads, at the choice and once at a launch; the frames download from a pinned libretro common-overlays commit, checked by size and SHA-256, into `<data>/opensu/overlays/`; the runner letterboxes the frame above the touch controls and places the picture in its picture rect. Shown in a hidden openSU with its own home on a NES test ROM: the first launch ran without the frame, downloaded the three images (SHA-256 matching) and said so, the second showed the NES frame in portrait (720x1560) and the CRT television with crt-lottes in landscape (1280x800); the runner showed all four layouts and a live `POST /video` change. Not yet: portrait NES art of its own (`docs/issues/nes-portrait-frame.md`), other consoles' frames, Android | partial | S040 | G001 |
| S062 | Frame generation on the remote play guest: the host streams at 30 fps or the game's own rate and the guest generates the frames between up to its screen's rate with the fork's LSFG 3 generator, the modules from the host's own `Lossless.dll` (`docs/plans/remote-frame-generation.md`). Linux guest, stage A, behind Custom frame generation and Stream rate 30 on a remote game: 30 real and about 60 shown frames a second, about 33 ms added; in-betweens at the half step unattended (412 of 457 at t 0.50), a skipped capture costs the two real frames before the pacer takes the step (7 of 740 off t 0.5 by more than 0.01, against 38 to 58 before); a faint streak beside a hard edge in some in-betweens is the Lossless shaders' own. Quality is scored by `tools/framegen_quality` (left-out frames made again and scored by PSNR, SSIM and FLIP against the real ones); openSU's own generator (`frame_gen` `flow`, no DLL) keeps what it cannot match instead of erasing it (no 30 Hz flicker, less detail lost than Lossless) and moves content in whole source pixels; by FLIP it is ahead of Lossless on Super Metroid's intro (25%) and demo (15%), level on most title screens, but behind on the rain and cave scenes (5 to 7%), Chrono Trigger's sub-pixel title zoom and the scroll ROM, so not yet better (`docs/plans/remote-frame-generation.md`, "Quality"); it is a choice in the settings (`framegen.generator`, Lossless default), run by the built-in runner on the core's frame (scaled up by `flowContentScale` inside, before the player's shaders, a real frame 36 to 43 ms later by arrival phase, 60 shown a second from Super Metroid's 50) and by the remote guest at 60 shown frames a second from 30; Adaptive generation waits until the stream itself falls short of its target, so a 60 fps stream under Smooth 60 keeps its GPU pictures (decode 3.2 ms, capture to submit 16.7 ms p50 on the Ally, 2026-12-08). A hardware decoder's pictures reach the generator, and its generated frames the shell, as DMA-BUFs with no readback (stage B, 2026-12-08). Missing: openSU's generator in Gamescope, the source pixel from the host, a cheaper search and frame between (19 M and 188 M texels read per real and generated frame at 1280x720), generator settings against the streak, the Android guest through `AHardwareBuffer`, Windows | partial | S041, S052 | G001 |
| S063 | Mayflash DolphinBar and real Wii Remotes (`docs/plans/dolphinbar.md`): the bar's mode and Bluetooth remotes found from the HID devices and said on Settings › Devices › Controllers; a Wii game on Dolphin keeps the player's real remotes while they are here and gets back a slot openSU emulated, emulated remotes only without them; built, tested with fake devices and proved in Dolphin on scratch configs with a fake bar (`docs/plans/dolphinbar.md` Proof), not tried on the real bar; a Wii Remote is a shell pad over Bluetooth or in a mode-4 bar's slot (sideways, upright with its Nunchuk, or its Classic Controller by button place), let go of while a Wii game plays the real remotes and taken back after; a Bluetooth remote's IR camera points the shell's pointer in the range fitted in Settings › Devices › Controllers › Wii Remote pointer, which also says where the sensor bar stands; Settings › Devices › Controllers › Wii Remotes in Wii games (Real when here, Emulated always); shown with fakes (a bar slot on a pseudo-terminal, uinput remotes) in a hidden openSU and in Dolphin, not on the real bar or remotes; a bar's remote does not point (its camera is not turned on over hidraw) | partial | S024 | G001, G003 |
| S064 | Interface themes (`docs/design/interface-themes.md`, `docs/plans/channels-theme.md`): a theme is a folder of data read strictly (palette, type, shape, spacing, tiles, Home options, sounds, music), shipped or the player's, chosen in Settings › Appearance › Interface theme, each listed once, with a Dark mode switch under it for one with a light and a dark side (`docs/plans/theme-dark-mode.md`), then the interface styles it works in, the one picked kept for each theme (`docs/plans/theme-decides-the-styles.md`); Backlit the default, every colour of which is the chosen game's, menus and Settings included (both sides shown in a hidden openSU at 1280 x 800 and a phone's 2728 x 1264: Showcase, the game menu, Settings and the other styles; `docs/plans/own-default-look.md`), then Marquee and Field (a slanted edge over square covers, large covers on map contours, the edge and the contours drawn by the theme's own sandboxed `theme.lua`; `docs/plans/theme-code-and-catalogue.md`), more to get, update and remove in Get more themes from a signed index (shown in a hidden openSU against a stand-in repository, offline and with a failed download; the public repository is not up yet), Glass and Channels, Wii-inspired, each with both sides (the dark ones: Home, a game's details and Settings shown in a hidden openSU, the top bar's glass and ink dark with them), with its own bell cues and a menu music loop (Settings › Audio › Menu music, Interface sounds' Theme's). Shown in a hidden openSU: Glass's frames match those before the change but for the new rows; Channels' frames show its palette, Nunito, its 4 x 3 pages of wide channel tiles filled by rows with wells, a page sliding on a turn and focus crossing its edge, the clock beside the dock (above it on a narrow screen) at 1280 x 800 and in portrait (`docs/issues/channels-layout.md`), its 12 cues loaded and its loop playing (SDL disk audio, about -30 dBFS). Not yet: seen on a phone or tablet, the pointer and touch walked by hand; the keyboard, mapping editor, chord list and volume display still in iiSU's colours | partial | S005, S019, S020 | G002 |
| S065 | Online play and LAN pairing over the player's own ZeroTier or Tailscale (`docs/design/online.md#tailscale-and-zerotier`, `docs/design/lan.md#discovery`): a code keeps Tailscale's and ZeroTier's addresses first, then the gateway's, from Lucent's interface list (`lucent::net`), with interfaces without a carrier (idle Docker and libvirt bridges) and link-local addresses left out; LAN discovery and the listener were already on every interface. Shown in `tools.nat_lab`: `zerotier` (symmetric NATs both sides, a `zt0` that is not the default route, two idle bridges) failed with `Failure::Unreachable` before (code locals eth0 and the two bridges, nothing on `zt0`) and connects after (locals `10.147.17.1 10.0.1.2`, 662 frames of netplay over `zt0`, state checks matching); `zerotier-lan` pairs over `zt0` on its own Avahi. On mGBA (built-in) as openSU downloads it, `zerotier` and `tailscale` show both players' A on both screens. Not yet: a real ZeroTier network (the checklist in online.md) | partial | S059, S050 | G001 |
| S066 | Wine games inside openSU's window on macOS, without Screen Recording (`docs/plans/mac-wine-embed.md`): winemac.drv's windows hosted as `CALayerHost`s under the interface, keyboard, mouse and the on-screen keyboard forwarded over `OPENSU_EMBED_SOCKET`, the raised window for any game that does not embed; Guide also opens the Games app (`docs/issues/mac-guide-opens-games-app.md`); Mac work abandoned (the user, 2026-12-10, Fedora) | partial | S004 | G003, G005 |
| S067 | The player's own folders in the library (`docs/plans/library-folders.md`): made by hand with an icon, nested, a game in several; Favourites (built in, Steam's favourites plus the player's) and any folder as a dock tab; automatic folders from Steam's store tags (New automatic folder takes any filters, plan 640; Local Co-Op held 59 games on this PC, 2026-12-08); the manifest's tags to come | partial | S001 | G001, G002 |
| S068 | Taking over a game played over remote play (`docs/plans/local-takeover.md`): Guide › Players › Continue here on the host ends the guest's stream ("Continued on <host>") and the game goes on here with its seat's port and profile, the first pad here playing a guest-started game's seat, its sound back on this output and this screen's size; a device without a linked profile or control asks for the seat (Continue here), the host's player answers as a join is asked. Shown with a hidden host in the headless Gamescope fork and a hidden guest, at the virtual pads (a hidden host's runner reads none); not between two machines | partial | S057 | G001 |
| S069 | Android TV and Google Play (`docs/plans/android-tv.md`): the TV launcher entry and banner, a TV remote as keys with Back leading out to the TV's home screen, a 5% title-safe margin, and Google Play's app bundle (`--store play`) without openSU's updater, libretro runner or any program download. Nothing of it seen on a TV yet; no 32-bit build | partial | S004 | G001 |
| S070 | Interface styles (`docs/plans/interface-styles.md`): whole interfaces to choose from in Settings › Appearance › Interface style, whose card shows each as a small picture from the player's covers; Tiles, and Showcase, the focused game's wide art over the screen with the library in rows of covers under it (the default theme starts in it until a style is picked in it), and Wall, covers from edge to edge beside a sidebar of icons. The picker, Showcase and Wall were seen on the Ally's library at 1920 x 1080, 1280 x 800 and 800 x 1280, in the light theme, with buttons and a finger; Tiles looks as it did before the styles, and Split, a list of names beside the focused game's page, was seen there the same way. A cover of another shape fills its tile or stands whole on a plain card, with a blurred copy behind it as a choice (422), seen in Wall. All three hold in a phone-sized window (411 x 914 dp) too | verified | S005, S064 | G002 |
| S071 | Installing a game on a paired device from this one (`docs/plans/install-on-another-device.md`, `docs/design/lan.md#installing-on-a-paired-device`): Install on <device> on a game's page, a device's whole list in Settings › Devices › Paired devices › Install games, the install queued there as its own, its progress and Cancel here, the licence agreement asked here, refusals in that device's words, the game playable when it ends. shown with hidden openSUs on one machine and a stand-in legendary, the licence question and a device that leaves by tests only; not yet a real store install between two devices | partial | S050 | G001 |
| S072 | Steam Workshop from a game's page, for games that come through fumarole (`docs/plans/steam-workshop.md`): the items subscribed to with their state, the game's Workshop by order, tag, words and page, an item's pictures and text, Subscribe and Unsubscribe; downloads in Downloads with Cancel; items kept up to date in the background (not yet tried; 641) | partial | S016, S035 | G001 |
| S073 | Friends: the account's Steam friends in a screen of their own, for Steam through fumarole (`docs/plans/friends.md`): who plays what, live; Join; messages as a chat (622); how the player is shown to them. Shown with a stand-in fumarole; the real session listed the account's friends and two of their changes, no real message or Join yet | partial | S016, S035 | G001 |
| S074 | Agent access (`docs/plans/agent-access-switch.md`): one switch in Settings and Quick settings that shuts the control channel to agents and, through the root helper, stops logins from elsewhere, and gives both back. The switch and the refusal shown in a hidden run; the logins only by the helper's tests | partial | S020 | G002 |
| S075 | Play from <host>: a paired openSU's GOG or games-folder Windows game runs here under Wine from its files on the host, read as they are asked for and kept on disk, writes kept here (`docs/plans/lan-game-drive.md`; shown with two hidden openSUs on one PC; not between two machines, not a GOG game; Epic, Steam and Android not started) | partial | S050 | G001 |
| S076 | The touch screen of a DS game by a finger or the mouse on the picture, on the built-in runner (`docs/plans/second-screen-device.md` step 1; shown with melonDS DS; not from a remote guest, not a 3DS game; the second screen on another device not started) | partial | S032 | G001 |
| S077 | Windows games of a Steam account installed and played on the Android device itself (`docs/plans/windows-games-on-android.md`): Install here on a paired computer's game opens the Steam sign-in, and on the MatePad Hades installs, starts to its menu and quits back to openSU, taking its files from a paired PC (526); left: GOG and Epic, 527, 528, a long play | partial | S004 | G001 |
| S078 | A program that asks for a file or folder gets openSU's own chooser in openSU's session (`docs/plans/file-and-folder-requests-from-games.md`): openSU answers the desktop portal, with the game named, several files, filters, a name to save under and the question before it replaces a file, all by controller; shown in hidden runs with SDL3 and raw portal requests; a Windows game under openSU's own Wine gets it everywhere, a desktop included, shown in hidden runs with a 32 and a 64 bit program; left: a run in the real login session, the tablet, a Wine runner with the change in players' hands, dialogs of Proton and of games' own (step 4), Linux programs on a desktop | partial | S004 | G001 |
| S079 | Play online with a friend who has no copy (`docs/plans/online-play-with-one-copy.md`): the friend is offered the host's stream; shown in `tools.nat_lab online-stream` behind two routers over an 8 Mbit/s upload; left: two homes, the friend's buttons in a game for two, a host outside Gamescope | partial | S057 | G001 |
| S080 | Fan ports with the SDK (`docs/plans/port-sdk.md`): options, quick saves and online play of the running port from openSU, hosted and joined by code from its page and the Guide; shown with the SDK's example port and, online, with X-Men Legends II between two openSUs in a hidden run; a paired openSU invited from the Guide; who gets the levels and mods the port shares, and a free port itself; mods installed from a file or from Thunderstore and GameBanana, turned, ordered and removed (`docs/plans/port-sdk-mods.md`), shown with the example port; left: two people playing, a real port's mods | partial | S004 | G001 |
| S081 | A running game suspended and resumed later (`docs/plans/suspend-a-running-game.md`): any game from the Guide's Suspend game, and one started for a remote play guest when its guest leaves or drops, held still with its memory in swap, and goes on from either openSU; shown with two hidden openSUs and a test program, and a real game held for 5 minutes outside openSU; a port with the SDK can suspend itself and outlive a restart; a game nobody touches suspended by itself, streamed or played here (`docs/plans/suspend-an-idle-game.md`); left: a real game through openSU, pads, hours, Steam-client games | partial | S052, S057, S068 | G001 |

## Capability details

### S002 — Steam library source

Reads app manifests across every library folder, install state from both
`StateFlags` and the filesystem, artwork from `librarycache` in the modern (hashed per-app folders) and
legacy layouts, and playtime and favourites from every user profile.

Verified against this machine and against a synthetic install: one installed
game, one known-but-absent game, one Steam component, artwork in both layouts, a
user profile, and a second library folder listed both directly and as library
"0". It reads **37 titles with artwork for 30**.

Three real defects were found and fixed by that test rather than by inspection:
the install root was read twice because Steam lists it as library "0"; a stale
library folder won over a mounted one because content-id de-duplication ran before
the folders were checked for existence; and an app appearing under both `Apps`
and `Favorites` produced two records, so the later one won and every favourited
game's playtime was zeroed.

### S019 — UI sounds

openSU's own sets (`assets/sounds/<set>/`: marimba, glass, pluck; MIT, synthesized by
`tools/sounds/`): one 48 kHz mono Ogg Vorbis per effect, loudness-matched by category, peaks under
-1 dBFS, loaded by `audio::SdlSoundPlayer::loadSet` and played one stream per effect. openSU
downloads none of iiSU's sounds. Settings › Audio › Interface sounds volume sets how loud they and the menu music play, 0 being off; Settings › Audio ›
Interface sounds (`settings::SoundSet`) picks Marimba (default), Glass, Pluck or iiSU's
(`app::InterfaceSounds`), read through `artwork::IisuPack` from iiSU's release APK placed in
`<data dir>/themes/iiSU/` (`artwork::IisuInstall`), offered only while it is there; an effect the
file lacks keeps Marimba's. An older `settings.json`'s `"opensu"` reads as Marimba.
A `--hidden` run opens no device unless `--sound`. Events (`input-sound.md` 3.4): Navigation on a
focus move or a press; EnterConsolesApps on A opening a console or launcher;
ExitConsolesApps on B back to Library; OpenAppRom on a game launch; Open / Close on a panel
appearing and being dismissed; OpenContextMenu / Close on the context menu and pickers. Enter, Exit
and the Domino cues are dropped when the same effect fired under 91 ms ago. L1/R1 switch the dock's
section and play the Domino cue for the destination's visible tile count (`audio::dominoFor`: 1, 2,
3-5, 6-11, 12+ tiles). Nothing plays while a game runs except the Guide menu's sounds. Without an
audio device the player logs one warning and is silent. Verified: every effect played by a
`--hidden --sound` run through its real input (Library, a console, its context menu and details
page, a launch, and L1/R1 over 1, 2, 4, 7 and 13 tiles), recorded from a private PipeWire null
sink and matched to its file (the earlier single set); the same walk with
Interface sounds on iiSU's and iiSU's Alpha 7.4 APK matched every effect to iiSU's file (log: "12 of
12 UI sounds are iiSU's"); unverified: iiSU's
4-stream cap (a repeat of one effect restarts it).

### S005 — Home grid

Rebuilt from iiSU's decompiled code (`reference/iisu/home-grid.md`, `motion.md`,
`input-sound.md`), not from screenshots. `OPENSU_HOME_MODE` picks the mode:

- `standard` (default) is iiSU's Flow grid: 3 rows, column-major, square cells,
  scrolling horizontally with iiSU's lead margin and eased scroll (`hx2.g`,
  `hx2.L`, `hx2.P`).
- `pages` is the Paged grid: whole 3-row pages sized by `zj2`, the next page
  peeking past a 36 dp gap, page changes instant, and the page pill (`wf7`).

Owners: `HomeLayout` (geometry, pure), `GridFocus` (neighbour search with
remembered row and column, then iiSU's pixel pass over every page's frames, which
is how focus crosses pages; pure), `tile_motion` (focus scale, domino entrance,
pulse, ring rotation, scroll easing; all time-based, pure), `TilePainter` (shadow,
sweep focus ring, glass chrome, cover-cropped art, platform frame, fallback
letter, in `tx2`/`tw2` draw order, always the dark variant as iiSU's home config
fixes `darkHeroScrim`) and `PagePillPainter` (dark variant). The shell composes
them under `Hud`: iiSU's single-screen top bar (`TopBarMetrics` for is7/hs7/a32.o
sizes, `StatusPillPainter` for the clock and battery, `TopBarLayout` for the pill and the launcher cells it paints and hit-tests at, `ClockText`
for o28.g's format and k42's minute tick), the corner hints and openSU's toast.
The battery comes from `device::BatteryReader` (`SDL_GetPowerInfo`, the system battery only), its
icon filled to the exact percentage from the right, charging with a bolt over the fill; the
12/24-hour choice from the LC_TIME locale in `config`. The title pill (`jj2.c`)
names the focused tile everywhere, Home included, where iiSU's Home shows none. There are no feature tiles or badges on game tiles.

The dock (`ui::DockPainter`, metrics `DockMetrics`, motion `DockVisibility`/`IconPop`,
`navigation.md` 1.2-1.5, 4) is a bottom-centre glass capsule with Home and Library icons and LB/RB badges, in the
variant matching the chrome (light). The icons are openSU's own SVGs (`assets/icons/home*.svg`,
`library*.svg`: a house and a controller, gradient body, white face, extruded edge; the active
section's `_selected` variant has a brighter gradient and a glowing face), shipped in the repo and
rasterised by `ui::IconAtlas` at the size each rests at, so every install, CI and the README draw
them sharp at any UI scale. It is shown always on Home, and on Library while pinned (default) or else for 1200 ms after
L1/R1 or a pointer resting where it is, with a 250 ms tween; it is not focusable. L1/R1 used to turn grid pages; they now cycle
`library::Sections` (Home, Library, wrapping), each section remembering its focus. Page turns
are D-pad only. The slide follows the dock capture (navigation.md 5.1): straight down while fading
(FastOutLinearIn, 125 ms), back up from below (LinearOutSlowIn, 170 ms). The glass blurs the scene
behind it with a real 8 dp Gaussian (`BackdropBlur`). Gap: the inner rim highlight is not drawn
(its clip is unrecovered).

Library's grid (`ui::section_view`; navigation.md 5) is 3 rows x 4 columns, column-major, paged
horizontally ("Horizontal Mode"); the earlier single-row render came from stale persisted settings
in the capture driver, not the layout. iiSU's XMB and Carousel were built and removed on the
player's word (2026-12-23, `docs/plans/remove-xmb-and-carousel.md`). START opens the Guide menu, which holds the page's rows (`app::ShelfOptions`);
a change is saved by `settings::Store`. iiSU's placeholders (empty glass cells, four pages minimum, `ou4.q`) are
left out everywhere (see the delta above). The ROMs category level's left inset equals Home's (8 dp
edge inset, measured the same in both captures). Page dots and the right arrow draw in WiiSu (Paged) mode
as in `home_dock_light.png`, which is a WiiSu capture; Library's grid has none, as in
`home_standard_light_initial.png`. Deviation: openSU opens the
cards page directly from START; iiSU goes START, "Customize Platforms", header arrow, cards. The
chooser lacks iiSU's options list below the cards. The title shadow numbers are a `// guess:`.

Home's shelf (`library::homeShelf`) is the store games installed here, a title installed in
several stores once, or the add tiles while it would hold nothing. Library's shelf (`library::libraryShelf`) is, in order: one launcher tile per store whose catalog
source is not absent (Steam, Epic, GOG: the badges' presence rule; a signed-out store keeps its
tile, captioned "Sign in", and A on it opens the store's sign-in page, `ShellApp::startSignIn`); one console tile per system with ROMs, in
`rom_systems` order; then the one Add tile. No game has a tile of its own on Library; 
Uninstalled store games are only inside the library pages, so Home does not carry hundreds of
titles it cannot launch.
A console tile is
openSU's own card (below): the platform's gradient deepened toward #1B1726 by 45% (a neutral
one for a system the gradient table lacks, such as PS4), openSU's drawing of the console at
36% of the side above the console's name and game count, and the platform frame with the
console's glyph in its tab. The name, and the count or caption under it, break at spaces onto as
many lines as fit the card when one is too wide, at one size each so the face rasterises two sizes. A launcher tile is the same
card in the store's brand colours with its Simple Icons logo above the name and count;
the Add tile is a dashed outline in the accent colour with a plus. A opens a console or a launcher
(`library::ShelfBrowser`, `library::Folder`) on its games; B returns to
Library with that tile focused. A launcher page holds the store's whole library, installed or
not, in catalog order. Titles are merged across
stores by normalised title (`library::titles`: ASCII letters and digits lower-cased, "&" as
"and", so "Hades" and "HADES™" are one; a title with no ASCII letters is never merged; a
store never merges two of its own games). One rule orders a title's copies
(`library::TitleCopies`, nothing saved): installed before not, within that the store copy last
played first, latest first, then Steam, GOG, Epic. The page a title is opened from changes
nothing, so a never played title installed on Steam shows Steam's tile, art and facts on Epic's
page too. A page of the player's own games or of another openSU keeps its own copy (`keepsOwnCopy`).
The grid's games come through the rule (`visibleShelf`, over the whole catalog so a filter cannot
change the top copy), so tile, details and a launch from the tile act on one copy. A store game tile on Home
and in search stands for the title across stores and carries small store icons in its
bottom-right corner for every store that owns it (`Game::ownedIn`, `ui::storeIconRow`). A
launcher page's tile carries none, nor do ROM, console and launcher tiles. Inside any of
them the title pill names the focused game. A store game with an update (S036) carries a down
arrow on the store icons' disc in its top-right corner (`ui::updateBadge`), openSU's own.
Nothing a large library does runs on the frame thread (measured on the 447-title Epic
library: `legendary list --json` 2.3 s to 10 s; cover decode 113 ms and upload 16 ms per Epic
image at full size, all of a shelf's tiles in one frame):

- Stores list on threads of their own (`library::CatalogLoader`, one per provider); the
  loop takes each listing as it arrives and rebuilds the catalog. A store whose first listing is
  not in is `Availability::Loading`: its Library tile reads "Loading", its top-bar badge spins,
  and A on it says it is loading rather than opening sign-in. A shelf still empty then (Home
  at startup) shows the cover spinner alone in the middle, with no tile and no heading
  (`HomeGrid::setLibraryLoading`, `/state` `libraryLoading`); shown
  in a hidden run on Fedora 2026-12-08 (`docs/issues/library-loading-visual.md`).
- Covers decode on a worker (`ui::ImageDecoder`), scaled to at most 768 px on the long side,
  and the frame uploads at most `Shell::uploadsPerFrame` (4) textures. Only tiles the layout
  owner places near the canvas (`HomeLayout::visibleSlots`, `ListLayout`'s rows)
  are decoded; textures are released oldest first outside that window once `Shell::residentLimit`
  (120) are held, and re-decoded from the file when the tile comes back. Layout, hit-testing,
  painting and artwork requests cost the same for 50 tiles and 5000 (unit-tested). Per-event
  work that is still O(items): D-pad focus search (`FocusGrid::of`).
- A game tile whose art is queued or downloading by the fetcher (`ArtworkFetcher::stageOf`),
  whose SteamGridDB cover is queued or being fitted while it has no art of its own (a Lutris or
  Steam shortcut import: `CoverFitter::pendingGames`, followed each frame by
  `SteamGridDbCovers::service`), or whose file is decoding, shows a rotating arc in the focus
  ring's cyan; the details page's cover shows the same arc over its placeholder while the grid
  says that game's art is on its way. A confirmed miss, an unreachable round or a fit that ends
  without a cover settles it and it keeps the first-letter placeholder. iiSU has no tile spinner
  (`launch.md` F), so the arc is openSU's own, drawn with the Material spinner
  (`drawCoverLoading`). The fetcher takes the games on screen first. Seen in a hidden run of 9
  fresh Lutris imports: the tile and the details cover spin until the fitted cover lands.
- Epic key image URLs with spaces are percent-encoded; one such URL used to end the whole round.

A tile loads its artwork when it comes near the canvas, so a shelf change or a download needs
no separate load step. A shelf holds copies of the catalog's games made before later downloads, so every rebuild
(`ShellApp::showShelf`) takes each game's file from `ArtworkStore::apply(shelf)`, then
`SteamGridDbCovers::apply(shelf)`.

SteamGridDB (`docs/issues/steamgriddb.md`) never replaces a source; with the player's key it
stands in for a cover in two cases. A cover whose shape is not Home's square tile (portrait if
width*5 < height*4, landscape if width*4 > height*5) gets SteamGridDB's first square grid (by
Steam app id, else by title search), kept as `<cache>/artwork/fitted/<id>`; a game SteamGridDB
has none for is kept as a `.miss` for 14 days (`artwork::CoverFitter`). "Choose artwork" on the
details page lists the cover shown now, the game's own when replaced, and SteamGridDB's covers
of every shape; the pick is kept as `<data>/artwork/chosen/<id>` (or `<id>.own` for the game's
own) and wins over fitting (`artwork::CoverOverrides`). The game's own file is never touched.
The key is read back at start from the Secret Service (else `<config>/secrets/steamgriddb-api-key`,
0600; `OPENSU_SECRET_STORE=file` forces the file) and goes only to the API origin as a bearer
token. Settings › Library › Artwork reads a sign-in step's end state and its news together
(`SteamGridDbAccount::take`), and Connect records the state it shows, so a sign-in that ends
before the next frame never leaves "Starting Steam" or a missing artwork request behind (the
`settings_controller` test failed about 1 run in 30 on these; after, none of these in 700 runs,
300 of them beside the whole suite repeated under -j16). Two copies run at once deleted each
other's scratch, so the test now keeps it under its process id. Checked in a hidden run against the API stand-in (`tests/support/steamgriddb_api_stand_in`,
`OPENSU_STEAMGRIDDB_API`): the key typed in Settings › Library › Artwork, six of the seven demo covers
(landscape screenshots) replaced by square grids, the square one left alone, the picker open with
its offers, and a picked cover shown on the details page and Home. Connect through openSU's own
Steam (Isolated, the player's real client, hidden run in the headless Gamescope fork,
`scratch/steamgriddb-signin/drive.py`): Steam started on demand when it had stopped, Big Picture
opened, Steam's windows shown, and Steam's OpenID "Sign In" page for SteamGridDB in front in
Gamescope's composite; Cancel closes Big Picture and hides Steam again. Not yet checked: the
player's "Sign In", the API page's key read and Generate on the real site, Normal mode against a
desktop Steam, the real API, the libsecret keyring at run time.

Artwork that no source has on disk is downloaded in the background
(`artwork::ArtworkFetcher`) into `<cache>/artwork` (`$XDG_CACHE_HOME/opensu`):
a Steam game's `library_600x900.jpg`, else `header.jpg`, from Steam's CDN; an Epic
game's key image from `Game::artworkUrl` (`epic::Provider` takes it from `legendary list
--json` `metadata.keyImages`: `DieselGameBoxTall`, else `DieselGameBox`, else `Thumbnail`),
kept as `epic/<app name>.jpg`; a GOG game's portrait cover, the `game.vertical_cover.url_format`
of gamesdb's `platforms/gog/external_releases/<product id>` (public, no token) with
`_glx_vertical_cover` and `jpg` filled in (342x482), else the library's `Game::artworkUrl` stem plus
`_196.jpg`, kept as `gog/<product id>.jpg`; a ROM's
box art from libretro-thumbnails, its file or folder name matched against the
system's `Named_Boxarts` listing (same name, else same title preferring the ROM's
own region, then USA, World, Europe, Japan; never a beta or demo; release numbers
and GoodTools region letters understood). A source's "not found" is kept as a
`.miss` for 14 days; an unreachable source ends the round without one. Listings
are kept for 30 days. Measured on this machine: 54 images on the first run, 10
misses (libretro lists only 67 PS3 and 12 Xbox 360 boxes, a PS4 folder named by
title id, two Steam apps without either image). An arcade game's box art is the `MAME` set's,
matched by its listed description. A PS4 dump shows its own `sce_sys/icon0.png` and is titled by
its `sce_sys/param.sfo` TITLE (trademark signs dropped), which is also its box art key. A Switch
game shows its own icon and is titled by its own `control.nacp` (`library::roms::SwitchInfo`,
`docs/issues/switch-art.md`): the folder's base file (title id ending `000`, else the largest
non-update), an NSP's PFS0 or an XCI's secure HFS0 partition, its Control NCA (the base title's
when an XCI also carries the update's) decrypted offline with the player's own keys from Eden's
`keys/prod.keys` and `title.keys` (`$XDG_DATA_HOME/eden/keys`, else Eden's Flatpak), a key the
file lacks derived from the master keys as hactool does. The American English title (else the
first language's) and `icon_AmericanEnglish.dat` (else the first icon) are kept as
`<cache>/artwork/switch/<size>-<mtime>.title` and `.jpg`, and the square icon goes through the
same tile and details cover path as a PS4 `icon0.png`. Without keys the tiles keep their file
names and iiSU's first-letter fallback, with one warning per listing. Verified on this machine:
27 of 27 Switch games under `/mnt/Boy/ROM/Switch` (NSP, trimmed XCI, folders of base, update and
DLC files) titled and shown with their own icons in a hidden run in 0.5 s, then 27 from the cache
on the next start (`scratch/switch-art/frame.png`, `shell-*.log`); the key derivation matches
every derived key in a real prod.keys (header key, 21 key area keys, 21 titlekeks). Not read: an
NSZ/XCZ whose Control NCA is compressed (`.ncz`), and NCA2 or older headers.

A ROM's tile title is `library::roms::cleanTitle` of its file or folder name: everything from
the first `(` or `[` goes (region, language, revision, dump flags, `Decrypted`, `-patched`), a
release number prefix goes, a trailing `, The` (also A, An, Le, La, Les, Il, El, Der, Die, Das,
Los, `L'`) moves to the front, and a name without spaces reads its underscores as spaces. The
artwork key stays the untouched name, so box art matching is unchanged. An arcade system's zip
is a MAME short name, so its title is the description libretro-database lists for it
(`sf2` is "Street Fighter II: The World Warrior (World 910522)"), cleaned the same way, and that
description is its artwork key, the name libretro's MAME box art carries. The
listings are `metadat/fbneo-split/FBNeo - Arcade Games.dat` (1,791,303 bytes, CRC-32 67cc252a)
and `metadat/mame-split/MAME 2016.dat` (2,118,571 bytes, CRC-32 1ecf3c2e) of libretro-database
commit `bf825e3ec48d` (CC-BY-SA-4.0), a short name in both read as FinalBurn Neo has it.
`ArtworkFetcher` downloads them in the background the first time the catalog holds an arcade
ROM and no `<cache>/names/arcade-<commit>.tsv` exists, checks size and CRC-32 against the pin,
and keeps the merged 11,491 short names parsed as that tab-separated file (488 KB). The ROM
provider only reads the file during `list()`, so a catalog read never waits on the network;
until the file exists an arcade game shows its short name, and the shell re-reads the catalog
when the names arrive (`Fetched::Kind::Names`). The pin and the cache file name change together
with the commit. iiSU itself scrapes ScreenScraper/TheGamesDB with per-user credentials and
ships only a Vita title-id table, so there was no iiSU name source to match.
Gaps: a ROM whose file name is a code on a system other than arcade (a Vita `PCSE00905` pkg)
keeps that name; the Vita table (`psvita_title_ids.json` in the APK) is
the candidate. A hash lookup is not done: the listings carry the CRC of the whole zip, which
differs between a user's re-zipped copy and the listing (`armwar.zip` and `avspu.zip` here match
neither), so it would only work for TorrentZipped sets. A game the two listings lack (newer than
MAME 2016 and not in FinalBurn Neo) keeps its short name.

Console art comes from one console art theme (Settings › Library › Artwork › Console art theme, `consoleTheme`
in `settings.json`, empty for the default; `assets/consoles/README.md`). A theme is a folder with
`theme.json` (name, note, `cards: "tile"` for whole-tile cards, `glyphs` naming a shipped theme
whose glyphs it uses) and `cards/<system>` and `glyphs/<system>`: an SVG is a white mask the tile
painter tints above the name and count, a WebP, PNG or JPEG a picture filling the card on the
platform's gradient (its longer side spanning it) with the name and count over its foot in white
outlined in black (gpu2d's `Typesetter::drawCentredOutlined`). `artwork::ConsoleThemes` lists the
shipped themes (Photos, the default, first), iiSU's and the player's own in `<data
dir>/themes/<name>/`; `ui::ConsoleArt` draws only from the chosen one. A system the theme has no
card for shows its gradient, name and count with no picture, and no glyph in its tabs when it has
none: no theme fills another's gap (`tests/artwork/console_theme_test.cpp`). A theme that fails to
open (iiSU's file gone) warns why and the default is shown whole.

- Photos (default, `assets/consoles/photos/`): one Wikimedia Commons photo for each of the 21
  systems, public domain by Evan-Amos (the arcade card is Sega's arcade stick) except the Wii U's
  console and GamePad, CC BY-SA 3.0 by Takimata (edited by Tokyoship), as no public-domain GamePad
  photo exists; that card is CC BY-SA 3.0 too, not MIT. Licence read from each file's Commons
  metadata, made into WebP cards (a white background cut from the edges, trimmed to the console, a
  light glow behind so dark hardware reads on dark gradients) by `tools/console_photos.py` with each
  original pinned by sha256; credits in `assets/consoles/photos/README.md`; glyphs are the
  Drawings'.
- Drawings (`assets/consoles/drawings/`, MIT): openSU's own silhouettes on a 64 x 64 box
  (body corners 4, detail corners 1.5, detail lines 2, screens and lids a 40% tone); a card shows
  the hardware (the SNES its controller, the Dreamcast from above), a glyph the thing held in the
  hand or the console's outline.
- iiSU: read from a file the player downloads from iiSU's releases page and places in
  `<data dir>/themes/iiSU/`, the release APK or its starter pack alone; openSU downloads none of it.
  `artwork::IisuInstall` lists that folder's `.apk` and `.zip` files and takes the release APK before
  a starter pack; `artwork::IisuPack::open` refuses, with the reason (logged), a file that is not a
  zip or holds neither `assets/iiSU_StarterPack.zip` nor `platforms/<console>.webp` cards. With no
  iiSU file there, neither the theme nor the iiSU interface sounds are offered; an older
  `settings.json`'s `iisuFile` is ignored. Cards
  come from the starter pack's `platforms/<system>.webp` and fill the whole tile (they carry their
  own frame and glyph); glyphs from the logos `assets/borders/border_pack.json` names, so the
  starter pack alone gives none. iiSU has no PS4 card, so that tile has no picture.

Checked in the running product: throwaway offline homes with one ROM per system show every theme
at tile size (Drawings and Photos with names and counts fitting, iiSU's whole-tile cards with PS4
bare), and Settings steps Drawings, Photos, iiSU (offered once its file is placed, another app's
APK passed over) and a user theme (`tests/app/settings_controller_test.cpp`). The README's
`library-photos`, `library-drawings` and `library-iisu` are the player's own library in each;
the rest of the README set is in Photos, the default.

A framed tile's tab (a ROM's, and a console card's own) carries its console's white glyph, as
iiSU's `IconComposition` does (`g24.e`): in the square at 45/1024 and 90/1024 of the short side
(`frameGeometry().glyph`, the tab's centre). A system without a platform gradient (PS4) has no
frame, so no tab and no glyph; its card still carries the drawing.

The status pill's bell column (iiSU `a32.n`; openSU has no notifications) holds the launcher badges
(`ui::LauncherBadgePainter`, mapped in `app::launcherBadges`): Steam, Epic and
GOG, each its Simple Icons logo in an avatar circle at a32.e's avatar size, spaced
rather than overlapped, with a presence dot (green ready, amber starting with a
spinner ring, red failed or blocked), then a Downloads badge while the Downloads page has a live
row, ringed with the bytes moved of all of them (or their mean fraction; a spinner when none
measures), which a click opens the page from. A launcher not installed has no badge; GOG is always
there, red until the player has signed in. Epic's
and GOG's state is the catalog's last read of them (`library::SourceStatus`): a
store whose tool is missing is absent, one that fails to list (Legendary signed
out) needs attention. `/state` publishes them as `launchers`
(`steam=ready epic=failed gog=ready`) and the open shelf as `shelf`. Icons are SVGs
rasterised by nanosvg at the drawn size (`ui::IconAtlas`). Verified headless at
1280x720: badges, console tiles, opening GameCube, the ROM title pill and B back
to the console.

Verified by `tests/ui` (layout numbers hand-computed from `hx2.g` and `zj2`,
neighbour and page-crossing rules, motion curves, tile geometry from `tj2.V`,
top-bar sizes at 640/853/1280 dp, clock formats, the battery fill and bolt colours),
`tests/device` (SDL's power states as the battery, controller batteries from a fake sysfs) and by rendering both modes
offscreen at 1280×800 and 1920×1080 and looking at them.

Stopgaps, each marked in code:

- WiiSu's 12 dp horizontal padding is not applied and `zj2` takes the grid gap as
  its spacing; the call site's arguments are unresolved.
- `hx2.z`'s cross-flow fallback for multi-lane tiles is not ported; every home
  tile is 1x1.
- Top bar: glass is the fill only (no border or shadow; the dock's glass has the blur); the `jj2.w` strip
  is not drawn; the status text row
  is centred after the launchers' column; text ink is the icons' `#4D4655`.
- Corner prompt panels: each prompt shows only while its button does something (Back in a
  folder, Details with a game focused, Select on a tile, Menu on Library); their glass is the fill only, like the top bar's.
- The battery is re-read on the clock's minute tick; there is no uevent listener.

Gaps: items are ordered by install state and recency rather than iiSU's user
arrangement; WiiSu placeholders do not take focus as they do in iiSU; held
keyboard directions repeat every frame.

Offscreen rendering is how the layout became checkable at all: the shell is a
Wayland window, which this machine's screenshot tooling cannot see. The shell draws the frame into
an offscreen gpu2d target and encodes it as PNG in memory, so a frame is a file.

Type is Cal Sans 1.000, iiSU's default face (`pp4.a`; the others it offers are Console Sans
and Arctainium), shipped in `assets/` under the OFL with the licence beside it. The file is the
Google Fonts build, which matches the one in iiSU's APK in metrics and Latin-1 outlines. Every
word on screen, the toolkit's screens and the home grid, top bar, dock, rails, volume display,
chord list, keyboard and toasts alike, goes through one face, `ui::InterfaceText`: hinted and
kerned, laid out by gpu2d's `Text`, which shapes with HarfBuzz and draws each character at its
fractional pen (SDL3_ttf only rasterises), so Cal Sans's 0.164 em space stays a gap in toasts and
captions. The iiSU-grid face (`TextGrid`, `Typeface`: unhinted, whole-pixel line box, letter
spacing) is gone; sizes are still Android's em in pixels. Checked in hidden runs at 1280x800 and
1920x1080 (`scratch/ui-toolkit/step4/frames/`).

Gap: at 1280x800 and 70% a subtitle's em is about 7 px and the space about 1.1 px, which shows as
a faint column rather than a word gap whichever way the glyphs are placed.

Every picture the shell draws (covers and heroes, the details page and cover picker's pictures,
console cards and glyphs, the SVG icons) is decoded by gpu2d's `ImageLoader` on its workers and
lands as a texture between frames, at most 4 MiB a frame (`Shell::uploadBytesPerFrame`); a tile
shows its placeholder spinner until its handle is ready, and a tile scrolled away before then is
cancelled. Nothing decodes on the frame thread. Measured on the maintainer's library (774 games in
All games, hidden window, `worstFrameUs` from `/state`, three runs each on a loaded machine whose
idle worst frame itself ranged 19-128 ms): choosing iiSU's console art (before, its downloaded
cards decoded on the frame thread; now, read from iiSU's APK) went from 89/92/266 ms
worst frame to 22/22/115 ms, and 60 tiles of All games scrolled at 0.06 s a step from 17/48/71 ms to
17/19/25 ms.

Gap: the per-platform HSL tinting the reference applies to artwork is not
implemented, so covers are shown at their store's own colours.

### S003 — Gamepad input

On Linux the pads come from `gamepad::EvdevPads` (the `PadSource` `openPadSource` opens there;
other OSes get `SdlPads`, S042). It reads every evdev node that is a gamepad (`BTN_SOUTH` and a left
stick), so a keyboard is never one, and watches `/dev/input` with inotify so a pad
switched on later is picked up; it skips openSU's own and Steam Input's virtual pads.
A handheld whose built-in controller InputPlumber presents as a Steam Deck HID device (a ROG Ally
on Bazzite) has it shown as an Xbox 360 pad while openSU's own Gamescope session runs
(`host::ReadablePads`, held by the session process, which outlives the shell), the targets put back
as the session ends, also when it is stopped from outside; verified on the ROG Ally with an
InputPlumber-injected press and a SIGTERM to the session.
With PowerStation (Bazzite, ChimeraOS) the Guide has a Power profile row: Quiet, Balanced,
Balanced+ or Performance set PowerStation's profile and a third, half, three quarters or all of its
most power (Balanced+ since 2026-12-22, not yet seen on the Ally)
(`host::PowerProfiles`); verified on the ROG Ally (Quiet: `quiet` at 10 W), and since 2026-12-06
with Boost 0, which PowerStation had derived as -25 and cut Performance to 5 W. Where the ASUS
armoury limits are, Settings › Performance › Power limits › Allow installs the root helper, which then
sets the platform profile and the limits itself, not PowerStation: the Allow row shown on the Ally;
the helper's power writes checked against a fake /sys; the install and a profile set through it on
the Ally wait on the player's administrator password. Settings › Performance lists the
readings now (power draw, CPU, GPU, fans, battery draw) and the limits in force, read again each
second it is shown (`host::PerformanceSensors`, `docs/plans/power-profile-details.md`), seen on the
Ally and the Fedora desktop; on the Ally the limits had gone back to the firmware's defaults after a set (`docs/issues/armoury-limits-reset-after-set.md`).
On a ROG Ally, calibrating a controller with the hall-effect correction measures the left trigger's
pull, which is then taken off the left stick's x (`gamepad::HallTerms`), with a deadzone round each
stick's centre; the Stick correction setting is gone since 2026-12-02
(plans/drop-stick-correction-setting.md).
Where the kernel exposes a handheld's stick ring lights (`*:rgb:joystick_rings`, writable by the
user), Settings › Devices › Controllers sets them: As the system set them (the default, nothing written),
Off, or one of nine colours at a brightness (`device::RingLights`). The ROG Ally's driver caps
each packed zone at 255, so its files can only turn the lights off; its colours go through a root
helper (`host::RootHelper`, which also sets the power limits) that Stick light colours › Allow
installs with one polkit password, sending the controller's own RGB command to its configuration
hidraw; through it the Ally also has Rainbow, the controller's own, and an older helper is offered as
Update. Colours verified on the Ally by the player with the lights' own helper; the bundled helper
replaces it, so the Ally asks to Allow once more.
Guide › Power ends with Quit openSU, asking first, outside the login session (a pad alone cannot
reach the OS's close); as the login session it has Switch to desktop instead.
`gamepad::PadTranslator` maps the kernel's gamepad codes to the shell's controls,
the left stick and hat included, so any driver following them works (xpad, xone,
hid-playstation, hid-nintendo). Held directions, from a pad or the keyboard, move
once and then repeat after 400 ms every 100 ms (`gamepad::DirectionRepeat`, iiSU's
95 ms throttle on Android's repeats). Tested: `pads` against uinput pads found by their own descriptors and marked as openSU's, so a second run or a running openSU never takes them (hotplug,
Steam's virtual pad ignored, disconnect, a game's mapping on the virtual pad, a motion node never
grabbed), `direction_repeat`, `pad_translator`. A game's button mapping (S033) applies only to
the virtual pad the game reads; the shell's controls are never mapped.

Inside Gamescope the shell holds the pads while its own window is in front (`gamepad::Claim::Shell`,
`app/pad_owner`), so the Steam client openSU runs never sees Guide; a Steam dialog in front gets
them, and the shell then hears only Guide, which brings it back (`app/focus_follow`). Big Picture is
closed whenever it takes the focus, except while openSU's own Steam shows the SteamGridDB sign-in
there: the pads are then lent to Steam as to a game (`PadOwner::lendToSteam`), virtual pads live while
Big Picture is in front, Guide bringing the shell back. As a window on the desktop the pads are
always grabbed and, with no game holding them, held for the desktop's windows with no mapping
(`PadOwner::serveDesktop`): the shell's window focused (SDL's input focus, `ShellWindow::hasFocus`)
reads them while the virtual pads rest, another window focused gets the virtual pads live and the
shell hears only Guide, nothing left held on either side at a switch
(`docs/plans/games-see-only-virtual-pads.md`). A hidden run leaves the pads free.
`docs/issues/guide-opens-steam-big-picture.md`. Tested: `pads` (Shell, Away, Free against another
reader), `window_focus`, `focus_owner` (the desktop's focus in and out, no held button left).
Gap: not yet seen on the real pad in the real session, nor on the desktop.

The GLFW reader this replaced had no mapping for the xone driver's Xbox
controller, so its buttons never registered, and counted a Logitech K400 Plus as a
controller; the keyboard path moved focus on every frame a key was down.

Keyboard and pointer: `input::keyBindings` is the one key table (arrows, Enter/Space, Esc,
F, Y, Tab = Select, E = Start, Q and R or `[` `]` for the tabs, S = Search); `ShellApp::handleKeyboard` reads it and the prompts
name its first key per button. `input::LastDevice` records which device gave the latest real
input (a pad button, a key, a moving or clicking pointer; a still pointer, a pad connecting and
the sticks inside the translator's threshold do not count); while it is the keyboard and mouse,
every prompt (`ButtonGlyphPainter`: corner hints, dock LB/RB, launch panel, Guide menu) draws a
key cap in the ring's size and stroke instead of the controller glyph. While a pad leads, the
mouse pointer is hidden over the shell (`ShellWindow::showPointer`); a mouse move shows it.

Mouse: `ShellApp::pointer` notes the device and hands each `PointerFrame` (the window's, or one the
control channel injects) to `Navigator::pointer` as Move, Press, Context (a right click), Wheel or
Leave; nothing else reads the pointer. The chrome screens (top bar, dock, docked keyboard, mapping
editor) take it first where their parts are, then the top screen, Home (`app::HomeScreen`, a
gpu2d `CellGrid` over `ui::HomeGrid`) at the bottom. Hover focuses the tile, card, row or key under
a pointer that moved (with the Navigation sound; a still pointer never refocuses); the dock lights
its item and slides in when the pointer rests where it stands. Left click on a tile is focus plus
A, on a dock item the section change, on a page arrow or dot the page turn, on a launcher badge
that store's tile in Library (or the Downloads page while it shows a download), on a breadcrumb
level going back to it; toolkit screens take clicks on their widgets. Right click is never Back: on
a tile it focuses it and asks for its menu (Options, as Select does), on a toolkit screen it is the
focused widget's second action, and outside an open menu it closes it. The wheel scrolls a toolkit
screen's list and on Home steps the way the pad does: a page in WiiSu, a column in Flow, a row
down Home's list. Hit tests are the widgets' frames and `HomeGrid`'s cells
(`HomeLayout::slotAt/pageAt`, `ListLayout::rowAt`). Tested: `home_screen_flow` (Home through the
navigator: focus, paging, LB/RB, A and Y, clicks on tiles and a breadcrumb), `home_layout`,
`list_layout`, gpu2d `navigator`, `cell_grid` and `tab_dock`, plus `last_device`,
`keyboard_bindings`, `dock_metrics`, `sections`, `control_channel`.
Checked on the real setup (`scratch/ui-toolkit/real/frames/`, against `before/`) at 1280x800 and
1920x1080: the Home grid, details with its hero, search with results and the Guide
over a stand-in game look as before; a moved pointer focuses a tile, a click opens its details and
a click on the Home crumb closes them.
Not clickable: the rest of the top bar, the corner hints, the toast. The sign-in
prompt is the Library launcher tile, so it takes the tile click. `opensu --render FILE --keyboard` draws the keyboard's prompts; `POST /input` takes `a keyboard`
and `/state` reports `inputDevice`.

Gap: not yet confirmed on the real Xbox controller, or the mouse behaviour above with a real
mouse (the control channel injects buttons only, so hover, click and wheel are covered by unit
tests, not by a driven run).

### S004 — Launch handoff

The game gets its own session so a shell exit or a hangup cannot reach it, and the
shell's window goes down once the game shows a window and comes back when it
leaves. Until then the shell shows a launch card over the grid (`ui::ProgressScreen`): the title, the
stage (waiting for Steam, updating with a bar, Steam's launch task, starting, loading) and B to cancel.
Inside Gamescope "shows a window" means a pid in the game's process trees owns an
entry of `GAMESCOPE_FOCUSABLE_WINDOWS` on the root (window, app id, pid triples,
the pid found by Gamescope); outside it there is no display to watch and a running
process counts. A game that leaves before it shows a window is reported as such.
The fork takes a window's override-redirect flag from its MapNotify (c95a82db). Wine creates
ELDEN RING's window override-redirect and clears the flag before mapping it; that change sends no
ConfigureNotify, so the fork kept the flag from its CreateNotify and the window was focused but
never listed. Its launch stayed on Loading and a remote guest got sound and no picture, as remote
play holds the picture until the game shows a window. Shown in a headless fork with an X client that
creates a window override-redirect, clears it 300 ms later and maps it: missing from the list
before, listed after; the X events of ELDEN RING's launch on the stage showed that sequence.
With it, ELDEN RING launched on Fedora from the Mac shows a window 5.5 s after it starts and the
Mac decodes the HEVC stream: the title screen at 1920x1080 (2026-12-14).
Verified in a headless Gamescope with an emulator that sleeps 6 s before opening
glxgears: the panel showed Loading and the shell hid at 7 s.
Hiding is a request to the main loop, not a call from the handoff thread: the
window belongs to the loop's thread, and there is no queue that makes its calls
safe from elsewhere. The launch thread only raises a flag.
Since 2026-12-03 games inside Gamescope run on the stage and show inside the shell's window, the
only one its Gamescope shows (`plans/opensu-hosts-game-view.md`); what follows is the earlier
shared Gamescope, where the shell was an overlay over the game's window. An overlay
is never focused, and a nested Gamescope with nothing focused unmaps its host window, so a game
between windows (a launcher or splash closing before its game window, Eden swapping windows, a
Wine game's first windows) showed the desktop for seconds. Now Gamescope focuses the shell in
such a gap, and the shell draws its ground there (`ui::Shell::setStandsIn`). Verified in a private
`kwin_wayland --virtual` desktop with a magenta stand-in behind openSU: with a launcher that closes
3 s before its game window, before the fix Gamescope's window left KWin for 3.1 s and the frames
showed the stand-in; after it the window stayed mapped and the gap showed openSU's ground.
A game reaches only Gamescope's displays: it inherits `DISPLAY` (Gamescope's Xwayland) and,
through `--expose-wayland`, `WAYLAND_DISPLAY=gamescope-0`; Isolated Steam's sandbox sets the same.
The fork serves `wl_subcompositor` and `wp_viewporter` (each surface composited at its viewport,
hidden from Xwayland) and reports xdg toplevels in `GAMESCOPE_FOCUSABLE_WINDOWS` with their pid,
so the handoff sees a native Wayland game as it sees an X11 one. The shell stays on X11 for its
overlay property. Shown in the headless fork: GE-Proton 11-11 notepad with
`PROTON_ENABLE_WAYLAND=1`, X11 notepad and glxgears in the nested session with nothing but
Gamescope on the desktop's `wayland-0`; KWrite (Qt on Wayland) launched from a hidden openSU, shown,
focused, the Guide opened and closed over it, and Close game back to Home
(`docs/issues/proton-wayland-games-show-no-window.md`). Not seen: the shell's own overlay drawn over
a Wayland game, as a hidden run never maps its window.
Every source records a `processHint` — the
Wine prefix path for Steam, the install folder for the others — which is what
identifies the game in the process table.

Waiting is two phases: the game must appear, then it must leave. Neither is a wait
on the child alone: `steam.sh` lives for hours and a launcher that hands off exits at once. A game
in a scope is there while its started process runs (`ProcessLauncher::startedRunning`), then while
the scope holds a process matching the hint. A command line is never the only word on the started
process: `/proc/<pid>/cmdline` reads empty while it execs, as `systemd-run` does into the program
(`docs/issues/launch-ends-as-it-starts.md`).

For a Steam game the handoff follows Steam's own launch (`steam/launch_activity.*`):
a recorder in Steam's SharedJSContext keeps each app's latest game action (id,
task, error, ended) and its running state from `GameSessions`. The launch's action
is the one whose id is newer than the id seen before `-applaunch`. While that action
is unfinished the panel shows Steam's task ("Synchronizing cloud", "Running
first-time setup", ...) and the appearance bound is not counting down. Steam
launches run in stages — Cuphead runs an install script under `reaper --verb=run`
for 10 s, idles 2 s, then starts the game — so the game is only "gone" when Steam
says it is not running, no process matches the hint and Steam's action is over.
An error Steam reports on the action (`AppError_N`, localized) is the failure. A
game Steam already runs is returned to without a second `-applaunch`, which would
only raise Steam's "Game already running" dialog. Non-Steam games keep the
process-and-window check, bounded at three minutes.

Verified: Cuphead at 3840x2160 in a headless Gamescope launches through setup to
its window with no false "closed before it showed a window" (the reported bug),
and the shell hides at the window. `handoff_test` covers a staged launch with a
gap, a Steam-reported error and a returned-to running game.

Gap: the user saw Cuphead drawn small in the top-left after opening the Guide
menu (`docs/issues/guide-shrinks-game.md`); not reproduced.

### S007, S018 — GOG library and store sign-in

GOG (`library/gog_auth.*`, `gog_token.*`, `gog.*`): openSU signs in itself, with GOG
Galaxy's own client id and secret as minigalaxy and gogdl do (GOG has no third-party
registration). `Auth::loginUrl` is the page the player signs in on; it ends on
`https://embed.gog.com/on_login_success?origin=client&code=<code>`, and `Auth::signIn`
exchanges the code at `auth.gog.com/token`. The token (access, refresh, expiry, user id)
is one JSON file, `<data dir>/gog-token.json` (`$XDG_DATA_HOME/opensu`, else
`~/.local/share/opensu`), mode 0600 in a 0700 directory, replaced atomically;
`Auth::accessToken` refreshes it a minute before it expires. The library is
`embed.gog.com/account/getFilteredProducts?mediaType=1&page=N` (minigalaxy's call): one
request per page returns id, title and image, so no per-game requests. Games are listed
not installed, with `Game::artworkUrl` set to GOG's image stem (`https:` + `//images-N.gog.com/<hash>`,
to which `_<size>.jpg` is appended; minigalaxy uses `_196.jpg`), the fetcher's fallback tile.
No token, or a refresh GOG refuses, is `Attention` on the GOG badge. Tested against a local
server (`tests/library/gog_test.cpp`); no real GOG account has been used.

GOG installs (`app::GogInstallJob`) take a Windows build from GOG's content system themselves
(`gog::ContentDownload`, 2026-12-25): the build's depots for every language or English and 64 bits, the shared
parts that belong in the game's folder, no DLC, as gogdl does. One routine installs, goes on after a stop,
updates and repairs: it reads the folder piece by piece and fetches what differs. The list of the last finished
run is kept (`<data dir>/gog-files/<id>.json`), so an update reads only the files that changed and deletes the
ones the new build lacks. Tested against a made-up GOG on loopback (`tests/library/gog_download_test.cpp`). On 2026-12-25 a
hidden openSU installed Flashback from the real GOG on Fedora: 469 files, 171 MB in 56 s, each the same as in the copy
gogdl had made.

A Linux build goes through gogdl, a `CliInstallJob` like Epic's: it runs `gogdl --auth-config-path
<file> download <id> --platform linux|windows --path <data dir>/gog-games/<id>`; gogdl is
Heroic's `heroic-gogdl` 1.3.1, installed with `uv tool install` pinned to a revision (`docs/guide/stores.md`).
Decisions:

- Token: `TokenStore` stays the only saved token. Before each install the job refreshes it
  through `Auth::accessToken` (openSU's refresh) and writes it for gogdl with
  `gog::GogdlAuthFile` into `<data dir>/gogdl-auth.json` (0600): gogdl keys credentials by
  Galaxy's client id with `access_token`, `refresh_token`, `loginTime` and `expires_in`
  (`gogdl/auth.py`). A download longer than the token's life makes gogdl refresh and rotate the
  token itself, so afterwards the job reads the file back, saves a changed refresh token into
  `TokenStore` and deletes the file.
- Platform: the library listing's `worksOn` (`{"Windows","Mac","Linux"}` per product in
  `getFilteredProducts`) is parsed into `Game::builds`; the install downloads the build its button
  names (issue 634), and with one on offer `linux` when GOG lists a Linux build, else `windows`, else fails with "GOG lists no Linux or Windows build of
  this game". Epic passes no platform.
- Progress and failure: gogdl logs `[PROGRESS] INFO: = Progress: 12.34 505/4096, ...` (no `%`);
  `library::install_log` parses that and legendary's line, and the ERROR/CRITICAL log lines of
  both; gogdl's `Unable to proceed, ...` line (disk space) is a failure too.
- Installed state: gogdl keeps no list and picks the game folder itself, so on success the job
  records `{path, platform}` in `<data dir>/gog-installs.json` (`gog::InstallRecords`); the
  provider reads it at each listing, marks the game installed and launches it with `gogdl launch
  <path> <id> --platform <p>`; a Windows install gets the Wine runner and prefix at launch
  (S038). Uninstall (S037) deletes the recorded folder only inside the root openSU
  gave gogdl, else only forgets the record. The record also keeps the installed build (S036). No
  repair yet; a game folder deleted by hand stays recorded.

Unverified: no real GOG download was made. gogdl's output format, the folder layout under
`--path` and `gogdl launch` come from reading gogdl 1.3.1's source and a fake gogdl in
`tests/app/install_job_test.cpp`; the `worksOn` field comes from minigalaxy's use of the same
endpoint and is only exercised against the fake GOG server in `tests/library/gog_test.cpp`, so a
real account's answer may differ (a product without it has no builds and cannot be installed).
Windows installs run under the Wine runner picked in Settings › Runners › Wine (S038).

Sign-in is a browser flow (`app::StoreSignIn`). On the Gamescope stage the page opens in openSU's
browser (`ShellApp::startSignIn`), which ends on the address or page text with the code; not yet
seen with a real account. Without a stage, `open` runs `xdg-open <page>`, so the player's default browser (Zen here) is used
and Flatpak browsers need no special case. The page is GOG's above, or Legendary's
`https://legendary.gl/epiclogin`, which redirects to Epic's login. A WebExtension,
`extension/opensu-signin/` (Manifest V3, Firefox/Zen 142+), watches for the two endings and
POSTs the code to `http://127.0.0.1:7311/signin/<store>`, then closes the tab once openSU
answered 200:

- GOG: `webNavigation` on `embed.gog.com/on_login_success`, the `code` query parameter.
- Epic: Legendary's login ends on `https://www.epicgames.com/id/api/redirect?clientId=...`,
  which answers JSON holding `authorizationCode` (this is what `legendary auth` asks the
  player to paste). The extension reads that response with `webRequest.filterResponseData`
  without changing it. Epic's code goes to `legendary auth --code <code>`; Legendary exits
  0 even when Epic refuses the code, so the Epic badge after the reload is the proof.

Loading it: `about:debugging` → This Firefox → Load Temporary Add-on →
`<datadir>/opensu/opensu-signin.xpi`, which `extension/CMakeLists.txt` packs and installs (gone at
browser restart). A Flatpak browser's portal file picker exposes only the chosen file, so the bare
`manifest.json` loads without `background.js`; the `.xpi` is one file. The port is the constant
`OPENSU_PORT` in `background.js`, openSU's default 7311; edit it when `OPENSU_CONTROL_PORT`
differs. The source and the `.xpi` lint clean (`web-ext lint`, `addons-linter`).

Verified (GOG): user-confirmed real GOG sign-in in Zen 1.23b (Firefox 157) with the extension
sideloaded into the profile, 2026-10-09. Epic's sign-in through the extension is not yet
verified against a live account, so S018 stays partial.

Known gap: the channel does not check `Origin` (`lucent::http::Request::header` now exposes
it), so any local web page can POST a code to it (a login-CSRF, not a credential leak).

### S012 — Control channel

A loopback HTTP channel, part of the product rather than a debug flag, so an
automated run can drive the shell with no controller and no compositor in the way.
`GET /state` returns the shell's state as JSON (`artworkPending`: tiles near the canvas still
showing the loading placeholder, downloading or decoding or not yet uploaded; `imagesPending`: pictures an open screen such as the details page still loads), `POST /input` queues a tap (press and release) of a button by
name (`guide+a` holds buttons together, `guide 1500ms` holds them up to 10000 ms, every later edge
queued behind the release), `GET /frame.png` returns the next frame as PNG bytes, `POST /quit` closes
the shell. `OPENSU_CONTROL_PORT` moves the port; it cannot be closed, because it
is how the shell is driven. It binds loopback only and names no file to read or
write — frames come back as bytes over the response.

Sign-in routes (S018), all `POST`: `/signin/gog/start` and `/signin/epic/start` open the
store's sign-in page in the default browser; `/signin/gog` and `/signin/epic` finish a
sign-in with the authorization code as the body (letters, digits and `-_.~` only; anything
else is a 400). A finished sign-in answers 200 `{"ok":true,"store":...,"message":...}`
and reloads the catalog; a store that refuses the code answers 502. The code is never
echoed or logged. There is no UI button for them yet.

The shell owns the GL context, so a frame request is handed to the main loop over
a condition variable and answered there rather than drawn on the request thread.
Injected buttons go through the same event path a real press takes, so what the
channel exercises is the shell's own handling and not a parallel one.

This is what made the interactive path checkable. Verified: state read, five
rightward moves walking focus across two pages, `start` returning to the first
tile, a frame captured after injection showing the focused tile's ring moved,
and `quit` shutting the shell down. The first launch through it is what exposed
the S004 wait defect.

### S009 — Rumble

Partial: a game's rumble reaches the real pad in session mode through the virtual pads, at the
Vibration strength ([plan](plans/vibration-strength.md); shown on the ROG Ally 2026-12-06). Missing:
the shell's own haptics (the GLFW reader that had them is gone), a built-in core's rumble on Android (elsewhere it is
built and tested, not yet felt), and
the strength on the Ally's pad in desktop mode
([issue](issues/inputplumber-ignores-rumble-gain.md)).

### S010 — Own login session

Partial: everything is built and unit-tested; no real login has been run.

`opensu --session` outside Gamescope runs `session::CompositorSession` with a native
`Output`, which is `gamescope --backend drm -- opensu --session` (the connector's
own mode; no `-W/-H/-w/-h/-f`, which are nested-only, and no `-e`: Steam is started
by openSU as in the nested session). The session entry (`Exec=<program> --session`,
`DesktopNames=gamescope`, `host::sessionEntry`) names what starts this openSU (`Config::program`:
the AppImage file from `APPIMAGE`, else the executable, installed or in a build tree); the two
root-run scripts in `packaging/` are built into openSU (`session_scripts.hpp`, generated), so
nothing about session mode depends on where or how openSU was installed.
SDDM here (0.21+) reads `/usr/local/share/wayland-sessions` and `/usr/share/wayland-sessions`
(`sddm --example-config`; `/etc/sddm.conf` sets no `SessionDir`), never `~/.local/share`.

Colour and night light. The desktop's live KMS state on HDMI-A-1 (`drm_info`, KWin 6.7.5, HDR and
wide colour gamut off, colour profile source sRGB, `rgbRange` Automatic, brightness 1) against the
fork's `DRMBackend.cpp:drm_prepare` in a login session:

| Property | Desktop (live) | Session | Effect |
|---|---|---|---|
| `HDR_OUTPUT_METADATA` | none | none (was a zeroed SDR-EOTF blob on an HDR10 TV) | the TV got an HDR InfoFrame; fixed in c1a4a171 |
| `content type` | Graphics | Graphics (was Game) | Game puts TVs in their game picture mode; fixed in c1a4a171 |
| `max bpc` | 10 | 10 with the 2101010 plane (was whatever the previous master left) | fixed in c1a4a171 |
| CRTC `GAMMA_LUT` | per-channel gains (1.1236, 0.9758, 0.8278) on encoded values at 4500 K, red clipped | none; the night mode in the composite | warm white kept at white's luminance; fixed in 4d39f793 and `night_mode` |
| `DEGAMMA_LUT`, `CTM` | none | none | none |
| `Broadcast RGB` | Automatic | Automatic | none |
| `Colorspace` | Default | Default | none |
| Primary plane | ARGB2101010, `COLOR_PIPELINE` Bypass | XRGB2101010, no plane colour (`AMD_PLANE_*` absent) | none |

KWin's transfer is the identity on encoded values (its LUT is linear in the input), as Gamescope's
SDR path (`color_helpers.cpp:buildSDRColorimetry` with `sdrGamutWideness` unset maps EDID primaries
to themselves). The other output settings change nothing in SDR at their values here
(`sdrBrightness`, `edrPolicy`, `maxPeakBrightnessOverride` act in HDR; `brightness` 1 dims nothing;
`iccProfilePath` empty), so the session does not read `kwinoutputconfig.json`, and does not follow
a desktop with HDR on. openSU shows the night light itself in the login session (`app::NightLight`;
Settings › Display › Night light: Same as desktop, the default, Off, or On at the desktop's night
temperature): the desktop's settings from `$XDG_CONFIG_HOME/kwinrc` `[NightColor]` and its day and
night schedule from knighttimed (`org.kde.NightTime`, D-Bus activated, which keeps the location and
the transition times KWin 6.7's DarkLight mode follows too), KWin's rule for the temperature, the
blackbody white point at white's luminance (computed; at 4500 K 1.107, 0.983, 0.812 against KWin's
1.124, 0.976, 0.828) as the fork's `GAMESCOPE_COLOR_NIGHT_MODE` (amount, hue, saturation, value),
looked at every 10 s. On a desktop it computes the temperature for `/state` (`nightLightKelvin`)
but shows nothing (`nightLightShown` false): KWin already warms openSU's window. Without
knighttimed the day temperature stands and a warning says why; GNOME's night light is not read.
Without plane colour properties Gamescope scans SDR planes out with no LUT, so the fork composites
while night mode is on (3f14f6e3). Gamescope's stdout and stderr, the shell's with them, go to
`$XDG_STATE_HOME/opensu/gamescope-session.log`, emptied at
each run and kept across restarts. Verified: `opensu --hidden` on the desktop reported 4500 K,
KWin's own `currentTemperature`; the Settings row in a real-setup frame; the desktop's KMS state
above. Not verified: any of it on the TV in a real session-mode login. A headless Gamescope does
not show the night mode in a `gamescopectl screenshot ... 4` capture: neither the atom nor a pure
red night mode nor `GAMESCOPE_DEBUG_HDR_HEATMAP` changed the capture, cause not found.

Install session mode (Power list outside the login session, `host::SessionMode`): "Install
session mode" shows while no entry for this openSU is in a directory SDDM reads or the selector is
missing; "Switch to session mode" once both are there. Install asks through `confirm` (what it is, that
openSU becomes its own login session on Gamescope with no desktop, that Power then Switch to
desktop comes back, what is installed where, that an administrator password is needed; Install and
Cancel by pad, keyboard or mouse; Back cancels, a right click is never Back). Install stages the
root step in `<runtime dir>/session-install` (owner only: the installer, the selector and the entry)
and runs, from a worker, `pkexec /bin/sh <runtime dir>/session-install/install-session.sh`, with a
card waiting for the administrator password; pkexec is found on
PATH, and without it Install says the package to install. The outcome is said: installed (and
checked in place), cancelled (pkexec 126, the dialog dismissed, before the installer's first line
`opensu-install: start`), or failed with polkit's or the installer's last line. A hidden run stages
the files, logs the command it would run and refuses, unless `OPENSU_ROOT_STEP` stands a harmless
program in for the installer, which then runs through pkexec; `OPENSU_SESSION_ROOT` points session
mode's detection at a stand-in folder, so a test run on a machine with session mode installed
still shows Install (`docs/guide/environment.md`, Testing polkit's questions). A hidden run refuses
both switches in `host::makeReadOnlySessionMode`, never reaching the selector or KDE's logout:
seen 2026-11-04 with a stand-in root holding an entry for the build's openSU and a stand-in
selector, Switch to session mode, Switch: "changes are off in a hidden run", the selector never
run, the desktop session still active. pkexec is openSU's own child
(`host_services`' stand-in records its parent), and polkit asks the agent registered for pkexec's
parent before the session's: openSU registers its own (`host/polkit_agent`, sd-bus) for its
process at start, as `pkttyagent --process` does, so the desktop's agent (KDE's
`polkit-kde-authentication-agent-1`, whose plain toplevel KWin may stack under the full screen
Gamescope or put on another monitor) is never asked for openSU's pkexec, and openSU's own
session, which has no agent, gets one. openSU's own card (`polkit_prompt_controller`) works with whatever PAM
stack polkit's service runs, with nothing tied to one module (`docs/issues/polkit-card-non-password-pam.md`):
the card opens when polkit calls BeginAuthentication, waiting with polkit's message, a sweeping bar
and Cancel and no field; each `PAM_TEXT_INFO` or `PAM_ERROR_MSG` replaces its note in place, waiting
or with a field (fprintd's "Failed to match" between tries); a field is added only for
`PAM_PROMPT_ECHO_OFF` (masked) or `ECHO_ON` (shown as typed), labelled with PAM's question, typed on
the pad's keyboard or a keyboard, and goes to polkit-agent-helper-1, after which the card waits
again while the answer is checked; the helper's `SUCCESS` closes it whether or not anything was
asked; a refused password is asked again with "That password was not accepted. Try again."; B,
waiting or asking, dismisses it (pkexec 126, "authentication was cancelled") and ends the helper
as polkit's own agents do: its stdin and stdout closed, then, if it still runs 200 ms later (PAM
holds it until a module returns: 2.3 s here under `pam_faildelay`), SIGTERM to its process group
and SIGKILL after 2 s, each logged as `[launch] SIGTERM to process group N: sent` or the error; a
helper no signal reaches (EPERM) is left to end on its closed pipes, which a module mid-wait only
notices when it returns. `Authentication` owns that state (`Prompt::State`
`Waiting` or `Asking`, the note, the question); the controller only renders it. Seen in hidden runs
with `OPENSU_ROOT_STEP=/bin/true` and `OPENSU_POLKIT_HELPER` scripting the helper's lines: a
note then a prompt-less success (card at once, note changed in place, closed on `SUCCESS`), a note,
a module's failure then a password field, an error between a hidden and a shown question, and
Cancel during a 20 s wait (the helper and its `sleep` gone); and with the real helper on
`pkexec /bin/true`, a wrong password (field, waiting through `pam_faildelay`, asked again) and
Cancel at the field (SIGTERM sent at 200 ms, the helper gone within 0.46 s of the press); a
stand-in that ignores SIGTERM and exits on stdin's end is gone with no signal sent. Earlier, inside the fork's headless Gamescope, the same wrong password and dismissal
under "Authentication is needed to run `/bin/true' as the super user". Unverified: the right
password (left to the player, who knows it), a real non-password module (fprintd, howdy, pam_u2f,
the remote-biometry module) end to end, a finger-typed answer (the control channel cannot inject
touch), and the real installer through the agent. Quitting openSU (`POST /quit`, SIGTERM) while an
authentication waits cancels it first (`PolkitAgent::shutDown`, called by the install flow before
it waits for pkexec), so openSU exits at once with pkexec and the helper gone
(`docs/issues/quit-hangs-during-polkit-authentication.md`).

The one root step installs, as root: `/usr/local/share/wayland-sessions/opensu.desktop`;
`/usr/local/libexec/opensu-session-select` (0755); and `/etc/sudoers.d/zz-opensu-session-select`
(0440, checked with `visudo -cf` before it is moved in, last, so a failure never leaves a rule
without its selector): `<user> ALL=(root) NOPASSWD: /usr/local/libexec/opensu-session-select
opensu, /usr/local/libexec/opensu-session-select restore`. Scope: one user (pkexec's `PKEXEC_UID`, named by `id -nu` and validated
`[A-Za-z_][A-Za-z0-9_.-]*`, not root), one root-owned program in a root-owned directory, and only
its two fixed arguments (sudoers matches the argument list exactly); it cannot run anything else.
`sudo -n` can use it without a password the way SteamOS's session switch does.

The selector is POSIX sh, not Python: it runs as root on a machine openSU does not control, needs
no interpreter, module path or environment (`PATH` and `LC_ALL` are set in it, sudo resets the
rest), and is about 150 lines to audit; the project's Python rule is for project tooling, not for a
shipped system helper. It takes exactly `opensu` or `restore`, anything else (none, two, other
words, empty, injection) exits 1 before touching a file, and `SUDO_USER` is only compared, never
written. `opensu`: with SDDM autologin configured for this user, writes
`/etc/sddm.conf.d/zz-opensu-session.conf` (`[Autologin] Session=opensu`; it sorts after
`kde_settings.conf`, so it wins); without autologin, sets SDDM's last session
(`/var/lib/sddm/state.conf`, `[Last] Session=`, the full path of the entry; SDDM's `StateDir`
default) so the login screen preselects openSU. It remembers the previous autologin and last
session once, in `/var/lib/opensu/previous-session`. `restore` removes the drop-in (what is left
is the player's own autologin session again) and puts the remembered last session back only if
state.conf still names openSU's entry. It refuses autologin for another user and a `Session=` in
`/etc/sddm.conf`, which SDDM reads after the drop-ins. `OPENSU_SELECT_ROOT` prefixes every path,
honoured only for a non-root caller (tests); under sudo the variable is dropped.

Switch to session mode: second press, then `sudo -n <selector> opensu`, then
`busctl --user call org.kde.Shutdown /Shutdown org.kde.Shutdown logout` (Plasma 6; the method and
its sibling `org.kde.LogoutPrompt.promptLogout` exist on this machine, read with `busctl --user
introspect`; `logout` skips KDE's own confirmation, which the second press replaces). SDDM then
logs in again to openSU. If the logout call fails the selection is undone with `restore`.
Switch to desktop in the session: `sudo -n <selector> restore`, then stop
`<session>-compositor.scope`; SDDM logs in again to the previous session (here `steam-picker`,
which starts Plasma while `~/.gamemode-session-flag` is absent). Superseded and deleted: the
`steamos-session-select` branch and `PowerAction::SwitchToDesktop` in `host::Power` (stopping the
Gamescope scope does the same without a SteamOS script). Kept: `host::DesktopRequest` and `main`'s
`startplasma-wayland` hand-over, as the fallback when the selector is not installed (a login
session entered through an entry installed by hand, no root helper): it works without root and
needs nothing from SDDM.
Abnormal end (`host::LoginSessionEnd`, run by `session::LoginSession` after the top-level
Gamescope ends): SDDM with `Relogin=true` and autologin on openSU logs in again at every end, so a
failing Gamescope (lavapipe: `Failed to initialize Vulkan`; Venus: abort) was a relogin loop of
about one login per second, and "Switch to session mode" would have trapped a user in it. The end
is abnormal when Gamescope exits non-zero or by a signal, or exits at all within 30 s of the start
(`quickEndWindow`; the inner openSU dying at once is also such an end), and nobody asked for it.
Not abnormal: SIGINT/SIGTERM taken by `CompositorSession` (logout, shutdown; `stopRequested()`),
and a Switch to desktop, which leaves the `DesktopRequest` note after the selector's `restore`
(now with the selector installed as well, not only for the fallback). An abnormal end with the
selector installed runs `sudo -n <selector> restore` (the one `host::runSelector`, shared with
`SessionMode`), so the next login is the previous session and nothing is tried again; a restore
that fails is logged as an error and the exit status stays non-zero. Without the selector openSU
changed no autologin, so it logs that and does nothing. This lives in the login-session path of
`main`, not in the session entry's `Exec`: a wrapper script would be a second implementation of
the same decision, would need the exit status and the stop request that only the process has, and
the entry would stop being `opensu --session`, which `SessionMode::installed()` matches. Residual:
a failure before `main` runs (a missing shared library, the loader) or openSU's own process being
killed by a signal cannot restore anything; the next login is openSU again until Switch to desktop
or a TTY.

Unverified: a real login on hardware, the DRM start of the fork on a real seat, libseat under
SDDM, Steam in the top-level session, `[Last] Session=` form and effect without autologin, the
root step through pkexec on a real machine, `visudo` and SELinux contexts on the user's
machine. Verified in the VM (`docs/vm-harness.md`), before pkexec: the install with a wrong then the
right password, Switch to session mode from Plasma, Switch to desktop, SDDM re-reading the drop-in at
relogin, and the abnormal-end restore against the failing DRM Gamescope (at most one failed openSU
login, then the previous session stays up).
Evidence: unit tests `session_mode`, `session_scripts` (the real scripts against a temp root, the
real `visudo`), `login_session_end` and `login_session` (fake sudo, selector and gamescope),
`session_install_controller`, `session_dialog`, `guide_menu*`, `host_services`; hidden-run
captures under `scratch/session-install/`; VM shots and journals under `scratch/vm/`.
Open VM finding: Plasma ending 10 to 30 s after the `startplasma-wayland` hand-over (selector not
installed) was seen in 2 of 3 early greeter runs and not reproduced since: 3 autologin and 4
greeter hand-overs stayed up for 140 s, as did 3 plain greeter Plasma logins
(`scratch/vm/fallback-*`, `greeter-*`). The hand-over environment is the plain one except the
entry's identity (`DESKTOP_SESSION=opensu`, `XDG_CURRENT_DESKTOP`/`XDG_SESSION_DESKTOP=gamescope`
from `DesktopNames=gamescope`); no `WAYLAND_DISPLAY`, `OPENSU_*` or Gamescope variable, same
session scope and fds (`scratch/vm/env-*.txt`). The early runs overlapped with host load and, in a
later batch, with a second harness loop, so they are not evidence. Whether the fallback stays is
undecided.

Picker integration is not done (it would edit `/usr/bin/steamos-session-picker`, which is the
player's own).

### S013 — Nested Gamescope session

Since 2026-12-03 (455a18e1b) only the login session runs openSU inside Gamescope. On a desktop openSU
is a plain window and games run on its headless stage (`docs/plans/shell-outside-gamescope.md`); the
text below describes the session as first built.

Outside Gamescope (`Config::insideGamescope`, from `GAMESCOPE_WAYLAND_DISPLAY`)
`session::CompositorSession` runs openSU itself as `gamescope -W -H -w -h -r -f --
opensu ...` with the current monitor's size and refresh from SDL's display modes
(`session::readMonitor`), in the scope `<session>-compositor.scope` with
`OPENSU_SESSION` set for the inner opensu. When Gamescope ends it stops every
other scope named `<session>-*`, and SIGINT/SIGTERM (blocked for the whole run; `launch::ProcessLauncher`
starts every program with no signal blocked) stop the session through its scopes. When Gamescope
ends abnormally (a signal or a non-zero exit) and neither a signal nor Switch to desktop's note
(`DesktopRequest::pending`) asked for it, the session's leftovers are stopped (the game and Steam
die with it) and a fresh Gamescope is started, logged as a warning, at most 3 times in any 2
minutes (`session::RestartBudget`); past that it gives up with an error and returns the crash's
status, which the login session then judges as before. Games are never wrapped in a Gamescope of
their own. The argument vector and the session's run, leftover cleanup, signal path, restart, cap,
no restart on a requested stop or on the way to the desktop (against a fake `gamescope` that
crashes N times) are tested. Not run: the restart with the real shell, Steam and a game in a real
session-mode login.
The binary is the pinned fork of S014, at `Config::gamescope`; a missing binary (openSU
configured with `OPENSU_BUILD_GAMESCOPE=OFF`) is a one-line error, not a PATH lookup. The
fork is built in podman (S014), so the host needs podman and nothing else.

### S014 — Alt+F4 in nested mode, S041 — frame generation (fork side)

KWin handles Alt+F4 and Alt+Tab as its own global shortcuts before nested
Gamescope sees them. KWin's Alt+F4 sends Gamescope's window a close, and stock
Gamescope answers a close with `raise(SIGTERM)` on every backend (3.16.29
`WaylandBackend.cpp` `LibDecor_Frame_Close`, `SDLBackend.cpp` 825), so the whole
session ends. KWin can block all global shortcuts for a window (`gamescope
--grab`) but not one, which loses Alt+Tab.

openSU therefore runs a fork, `SomeoneIsWorking/gamescope` branch `opensu`, pinned
to commit `f187ad0b8c3530e2da06b3f8d8d735dbea6696c0` (3.16.29 plus twenty commits).
It adds `--close-focused-window`: a host close request sends `WM_DELETE_WINDOW`
(or the xdg close) to Gamescope's focused app window and the session keeps
running. `gamescopeArgs` always passes it. The other three are upstream's
`WaylandBackend` fix series (c50ddfa9, 6867f509, e0602ccc, cherry-picked): with no focus window
Gamescope unmaps its toplevel with a NULL buffer, and the next frame attached a buffer before the
host's new configure, so KWin killed the connection (`xdg_surface` error 3) and the session with it
whenever a game quit to nothing (`docs/issues/nested-gamescope-dies-on-game-quit.md`). The last
three end the session on a dead host connection instead of aborting: upstream PR 2393's
`WaylandBackend` input thread shutdown (b35aaa12, cherry-picked), a failure exit status for that
shutdown (`ShutdownGamescopeOnError`, 883b7842), and the host display's hangup left to the read
that reports it (79db8c0d; `IWaitable::OnPollHangUp` aborted first). 6654c87f includes `float.h`
in `wlserver.cpp` for `DBL_MAX`, which the AppImage's Ubuntu 24.04 build (Clang 22, libstdc++ 14)
does not get through other headers. e297b648 adds `GAMESCOPE_HIDE_STEAM_CLIENT`, a root CARDINAL:
at 1 Steam's own windows (app id 769 or `STEAM_GAME` 769, `STEAM_BIGPICTURE`, or owned by a `steam`
or `steamwebhelper` process, `window_is_steam_client`) are left out of the focus candidates
(`GetPossibleFocusWindows`), so out of focus, the composite and `GAMESCOPE_FOCUSABLE_WINDOWS`, and
out of the overlay and notification picks; games Steam starts are untouched. openSU sets it to 1
while its own Steam (Managed or Isolated) is logged on (`docs/issues/integrations-opt-in.md`). f220aa56 and 7b41ee21 add frame generation for the focused window (`src/FrameGen/`), driven by
root atoms: `GAMESCOPE_FRAMEGEN` (0/1), `_MODE` (fixed or adaptive), `_RATIO`, `_TARGET` (0 the
display's refresh), `_MAX`, `_TOLERANCE` and `_DLL`. Gamescope copies the window's last three
commits; `FramePacer` plans the in-between timestamps (any fractional ratio, or adaptive to a
target with a maximum per real frame, tolerance with hysteresis and a 10 fps floor) and picks one
image per vblank; `paint_window` shows it, PipeWire too. 04dbe4f1 moves the composite GPU
timestamps into `CGpuTimestamps`; 25cb24bb adds the generator, `CLosslessSynthesizer` (our MIT
code, `docs/design/frame-generation-spec.md`): it reads the LSFG 3 SPIR-V from the player's
`Lossless.dll` named by `_DLL`, checks every module's interface against the spec and otherwise
refuses (logged once, real frames only), and runs the per-real-frame and per-generated-frame passes
on Gamescope's device, FP16 when the device has it. d155d8c9 measures the base rate from the
commits' ready times over a full 15-interval history in both modes, without the outlier that
restarts it (`docs/issues/adaptive-lsfg-vk.md`, "Base rate after a change"). 3f14f6e3 makes the
DRM backend composite while `GAMESCOPE_COLOR_NIGHT_MODE` is on when the planes have no colour
properties, since scanout would skip the LUT that carries it (S010). 4d39f793 adds an optional fourth
night mode value, the tint's HSV value, so a warm white can keep white's luminance and clip past
full as KWin's does; c1a4a171 sends no HDR InfoFrame in SDR, content type Graphics and `max bpc`
from the primary plane's format, as KWin's desktop output (S010). New atoms `_GENERATOR` (1 is the linear blend,
kept as an explicit test choice), `_PERFORMANCE` and `_FLOW_SCALE` (percent). Verified headless:
motion-interpolated frames with fixed 2x and adaptive 43 to 60, unchanged pacing, no validation
message from the generator, GPU time per generated frame (`docs/issues/adaptive-lsfg-vk.md`,
"Lossless generator"). openSU sets the atoms for the game in front (below). The shared third-party prefix builds the pin
(`cmake/thirdparty/Gamescope.cmake`: meson, release, Clang; the layer and the tests are off) once
per pin, toolchain and build image, in the build image that has its dependencies; a build tree
copies the binary to where `Config::gamescope` finds it and checks it with `ldd`
(`cmake/Gamescope.cmake`), in the build tree and installed. A pin change is a new prefix, cloned
afresh, so the version header (`git describe`) follows the pin.

With no game running, the focused app window is openSU's own, so Alt+F4 reaches
SDL as a window close request: `ShellWindow::pollEvents` returns false, which ends the frame loop in
`ShellApp::run`; it stops the control channel and returns, the window closes with `ShellApp`, the inner openSU exits, Gamescope ends with its only client and
`CompositorSession` stops the session's scopes. That is the intended desktop behaviour.

Verified (virtual `kwin_wayland`, a KWin script closing Gamescope's window, an
`xmessage` client): without the option Gamescope exits on the close; with it, on the
Wayland, SDL and xdg paths, the client's window closes and Gamescope stays up, and
a second close with no app window left is ignored. Evidence:
`scratch/gamescope-fork/test/` (`run_case.sh`, `close_gamescope.js`, per-case logs).
The ExternalProject recipe was built in a Fedora 44 image with all dependencies and
a second build compiled nothing. Not verified: a nested session in the real KDE
session, the shell's own window closing there, and Alt+Tab staying with KDE. The
fork is built without Gamescope's Vulkan WSI layer; whether a game needs it
nested is untested.

### S041 — Frame generation settings and the game in front

`settings::framegen_settings` owns the keys, kept on the setting layers like the video keys
(`settings::setting_choices` is the choice-list owner both use): `framegen.mode` (off, fixed,
adaptive), `framegen.ratio` (1.25x to 5x), `framegen.target` (`display` or 30 to 240 fps),
`framegen.max` (1 to 8), `framegen.tolerance` (0 to 10 fps), `framegen.performance`,
`framegen.flow-scale` (25 to 100 %), and above them `framegen.preset` (off, smooth-60, display,
custom; only Custom uses the detail keys, and choosing it seeds them from the preset it replaces).
Every default is off. A store game has the Global and Game layers; a ROM game also its console's and
its emulator's (the core layer, settable from Settings › Runners › Emulators › Built-in cores).

`app::GamePresentation` is the one owner of the atoms. Each frame the loop hands it the game in
front (`ShellApp::gameInFront`: the running game, unless `FocusFollow` sees another window in
front); when that changes, or the tabs change a value, it resolves the game's keys and writes
`GAMESCOPE_FRAMEGEN_DLL`, `_MODE`, `_RATIO`, `_TARGET`, `_MAX`, `_TOLERANCE`, `_PERFORMANCE`,
`_FLOW_SCALE` and then `GAMESCOPE_FRAMEGEN` 1 on the root (`session::RootProperties`), or only
`GAMESCOPE_FRAMEGEN` 0 for off, no game in front, or no DLL. `library::findLosslessDll` looks in
every folder `steam::Library::libraryFolders` reads from `libraryfolders.vdf`, at start, when a
game comes in front. The output exists only on Linux inside Gamescope
(`game_presentation_gamescope.cpp`; `game_presentation_none.cpp` elsewhere). `supported()` (Linux)
decides whether the settings show; `active()` whether frames are generated now.

The layered editor's Frame generation section: a summary line ("Adaptive · target 60 fps · up to
3x · tolerance 5 fps") over the generator's source ("Lossless Scaling's shaders, from your Steam
install", or "Needs Lossless Scaling, installed through Steam"; outside Gamescope "· outside
openSU's Gamescope session, for games the built-in runner plays"), then the preset row, then with Custom the detail rows the pacing uses,
each with a help line, a source chip and "Use … from …". Evidence (`scratch/ui-toolkit/step2/frames/`):
`gamescope-1280-01..04` (a Steam game inside the headless fork, `WAYLAND_DISPLAY` empty, fake
`Lossless.dll`), `after-1280-07..09` and `after-1920-07..09` (Kirby, outside Gamescope).

Outside Gamescope `GamePresentation::runnerLossless` hands the DLL to a built-in core's launch
(`--lossless-dll`, `app::retro_launch`), and the runner (`retro::FrameGeneration`) runs Lossless on
the core's frames scaled up 4x nearest (`frame_gen::scaledUp`): on the frames at their own size it
smears pixel art. Inside Gamescope the runner never gets it, so the game's frames are generated once.
Verified (`scratch/lossless-runner/`): the hidden runner on Super Metroid (Europe), adaptive to the
display's 60: 900 real, 1075 shown, 706 generated, 0 dropped, real frames 41 ms after the core drew
them on average; six consecutive frames of the zoom-out move evenly with the pixels kept square
(`run1/sheet-motion.png`); a cut blends the two scenes in the frame between (`run1/sheet.png`). A
hidden shell outside Gamescope, Steam listing a library with `Lossless.dll`, Smooth 60 on Game Boy
Color, launched uCity with `--lossless-dll` and its runner logged Lossless at 4x, held within the
tolerance at 59.7 fps.

Verified (`scratch/framegen-settings/`, `tools/proof.py`, `tools/frames.py`): a hidden openSU in
the headless fork (`build/agent-lossless`, 25cb24bb, 1280x720 at 60 Hz, `DISABLE_LSFG=1`), with the
environment Gamescope gives its child, launches Super Metroid (Europe), 50 fps, on Snes9x. The
proof's copy of the runner drops `--hidden` so its window is inside the headless Gamescope; no
process held a socket to the desktop's display (checked while the game came up). Run
`runs/found-2`, scratch HOME whose Steam lists a second library holding `Lossless.dll` (a symlink
to the player's):
- Game in front, nothing set: `GAMESCOPE_FRAMEGEN` 0; PipeWire 49.5 shown/s, at most 51 new
  images in a second.
- Super Nintendo tab Fixed 1.25x: the atoms read `FRAMEGEN 1, MODE 0, RATIO 1250` and the DLL
  path in `library2`; the Game tab shows Mode "Fixed, From Super Nintendo".
- Game tab Mode override Adaptive, Target override 60 fps: `MODE 1, TARGET 60000`; Gamescope logs
  "Pacing generating at real 16: base 50.26 fps, target 60.00 fps" and, every 2 s, 50.0 real/s,
  58.5 to 60.0 shown/s, about 50 generated/s, 0 or 1 dropped; PipeWire 60.0 shown/s, up to 62 new
  images in a second (`frames/adaptive60-*.png`: four consecutive shown frames of the attract demo).
- Game tab Mode override off, live: `MODE 0, RATIO 1250` again, "From Super Nintendo".
- Close game: `GAMESCOPE_FRAMEGEN` 0; openSU logs "frame generation off: no game in front".

Verified nested (`scratch/framegen/`, `tools/fg.py`, `tools/measure`): the player's own data,
config and `Lossless.dll`, the fork at `7bc32a74` in the nested (Wayland) backend on a private
3840x2160 60 Hz KWin, openSU `--hidden` inside it with `DISABLE_LSFG=1`, Absolute Drift (GOG,
native, Unity GL) at 4K capped by MangoHud's GL limiter. Each preset and Custom row reaches the
atoms and the fork's log (`Frame generation on, …`, `Lossless.dll 3.2.2.0 loaded: …`,
`flow 3263x1835 (scale 0.85)`) while the game runs; target 30 at a 30 fps game logs `Pacing within
the tolerance`; Off live writes `GAMESCOPE_FRAMEGEN` 0. A Global Smooth 60 under a game's Off keeps
the game off; clearing the game's preset makes it Smooth 60 "From Global", with the preset's
values over the game's leftover detail keys. Measurements are in the card ("Nested proof").
- `runs/missing-3`, no Lossless Scaling in any library: the group shows only its heading with the
  explanation on the Game and Global tabs; `GAMESCOPE_FRAMEGEN` 0.
- `runs/outside-tabs`, the hidden shell outside Gamescope: the tabs show the video rows only.
- No overlap in any shell frame (`frames/shell-*.png`).

Not run: a store game (no Steam in the proof), the quick menu over a game in the real nested or
DRM session, Settings › Runners › Emulators rows for these keys (not built), and a non-Linux build (the
none backend passes `-fsyntax-only`). The fixed mode's first pacing line after a change read a base of over 1500 fps (fork side,
`FramePacer`); fixed at `d155d8c9`, shown headless with live switching but not yet rerun in
this proof. The -11 exit in the proof's reports was openSU's, from builds before 5603e2e
(`docs/issues/shell-sigterm-crash-with-game.md`); Gamescope exits 0.

### S015 — Owned instances

Every scope openSU creates is named `<session>-<role>[-N].scope`
(`Config::session`: `OPENSU_SESSION`, else `opensu-<pid>`), and is a transient
systemd user scope (`launch::ProcessLauncher`'s Linux backend), so processes that setsid or double-fork
stay owned. Where `systemd-run --user --scope` cannot reach a user manager (no systemd, a container,
a login without one), each launch runs under a keeper of openSU's instead, chosen once at start-up
and logged (`launch::chooseContainment`, `docs/issues/launch-without-user-manager.md`). The keeper is
the child subreaper of the game's tree, ends it as the scope does (SIGTERM, SIGKILL after 5 s) and
ends it as well when openSU exits or crashes. Shown with a GBA game played and closed from the Guide
without a session bus, nothing left running (`scratch/zerotier-lab/keeper-run/`), and in
`process_launcher_test`. A non-Steam game runs in its own scope,
stopped when the game leaves. A Steam game is handed to the background client
(`steam -applaunch`). Close game in the Guide menu ends either. A game in a scope
(ROMs on `opensu-retro` or a standalone emulator, GOG and Epic games under Wine) is stopped:
`systemctl stop` SIGTERMs every process in the scope, and systemd SIGKILLs what is left after
`TimeoutStopSec=5`, so `opensu-retro` writes save RAM and destroys a GPU core's context before it
exits, and a game that ignores SIGTERM or hangs is gone within 5 s. A Wine game gets the same
SIGTERM and the same 5 s bound; whether a Windows game under Wine saves on SIGTERM is
unproven. A Steam game does not take this path: it has no scope of openSU's, and the reaper whose
command line carries `AppId=<id>` and everything below it are SIGKILLed at once
(`launch::ProcessTree::killMatching`), leaving the client up, and the close returns once Steam no
longer says the game runs (`Handoff::endSteamLaunch`). The menu only raises the request;
the launch's own thread does the stop and the wait, so the shell keeps drawing however long the
game takes to go. The shell's own exit (SIGTERM) closes a running game the same way and
waits for its end before it tears down: `GameLaunch` owns the launch thread and joins it, so a
hidden shell SIGTERMed over mGBA Kirby exits 0 with the `.srm` written, 19 of 19 that reached the game
(`scratch/sigterm-crash/runs/fixed-summary.txt`; before, 5 of 6 SIGSEGV). Proof (`scratch/close-game/runs/`, hidden shell, scratch XDG dirs): before the
change Close game ran `systemctl kill --signal=SIGKILL` and the runner logged no exit
(`before-mgba/`); after it, mGBA Kirby logged `ran 693 frames` (`after-mgba/`), Mupen64Plus-Next
Ocarina of Time `ran 1699 frames` then `the core's Vulkan context is destroyed` (`after-mupen/`),
a close 0.6 s after launch wrote Kirby's `.srm` at exit, its mtime the close (`after-mgba-quick/`),
each toasted "… closed" with the scope `Stopped`, not killed, in the journal; a stand-in emulator
that ignores SIGTERM got it at 18:40:18.588 UTC and systemd's "Stopping timed out. Killing." at
18:40:23.599 (`after-term-ignoring/`). Unproven: a Wine game closed this way. A game's program path and arguments reach it as given, `$` included
(`--expand-environment=no`). Scope ownership, escape-proof stop, tree kill and force-close are
tested with real processes and a fake `steam`; a real Steam launch is not yet exercised.

### S023 — Guide menu, S024 — Devices, S025 — Guide + A

Guide (a tap on the pad's Guide button, which comes out on release so Guide + A can be a chord, or
Shift+Tab, Steam's overlay key, read from the window's keys over a game) opens one menu down the
left edge, on the `gpu2d::ui` toolkit (`GuideMenuScreen`). Its places: Home, Library and, straight over either, Search outside a
game; Resume, Close game, Game settings, and for a game on `opensu-retro` Save state, Load state and
Reset game over one; then Devices, Downloads, Settings and Power. Beside them stand the changes
made in place, each of which exists only here: Volume, Mute, Brightness (where a backlight exists)
and Interface size; straight over Home or Library, then the rows that do something on that page
(`ShelfOptions::rowsFor`: the filters, Icon size, Sort by, in Library
the pin too), each kept at once and shown on the page behind. Start opens and
closes the menu on Home and Library. Right from a place reaches Volume, where Left goes back to the places until A
holds the slider (then Left and Right change it, A keeps it, B puts it back); Guide + A (Ctrl+Tab on
a keyboard) opens the same menu with Volume focused. Close game, Load state, Reset game, Restart, Shut down and Switch to
session mode ask first through the one `confirm` dialog (its action focused, so A, A does it). Power opens a list over
the menu (Sleep, Restart, Shut down, Install session mode or Switch to session mode; with
`--session` Switch to desktop, since quitting the login session only makes the display manager
start it again; untested against the real session), and is left out when it would be empty. There
is no Quit: the OS's close (Alt+F4, ⌘Q, the close button, or the control channel's `/quit`) ends a
running game first, through Close game's path, and openSU once it is gone (`ShellApp::stillOpen`). Sleep, Restart and
Shut down are `systemctl suspend|reboot|poweroff` through `host::Power`; the session entries are
S010. Over a game it draws through the Gamescope overlay (`GameScreen`).

By screen (hidden frames, 2026-11-11, `docs/issues/guide-over-home-full-width.md`): at 1280 x 800,
on a tablet in portrait and on a phone in landscape the places stand beside the quick rows with the
page showing to the right; under 572 dp wide (a phone in portrait) the places stand above the quick
rows; where that is too tall (split-screen) both share the height and scroll, clear of the hint
bar. A hidden run's frames no longer follow the desktop's scale: its screen is `OPENSU_WIDTH` x
`OPENSU_HEIGHT` pixels at `OPENSU_DISPLAY_SCALE` per dp. A window on a display opens in dp
(`docs/issues/window-opens-in-pixels.md`), unit-tested, not yet seen on a visible window.

Display scale (2026-11-11, `docs/design/sdl3-gpu-shell.md` 4.1): openSU draws at the output's
pixels and a dp is the display's scale times Interface size; the fit to an 853 x 480 dp canvas is
gone. `display::DisplayScale` decides for the shell and the runner: a stated scale, the window
system's, else the recommended one (KWin's rule in 25% steps; a TV or an unknown screen by its
short side over 864 dp, so 4K is 2.5). Shown on hidden frames at 3840 x 2160 at 2.5, 2560 x 1440
(recommended 1.75), 1920 x 1080 and 1280 x 800 at 1 and a phone and tablet in portrait, in both
themes, and by a hidden run in a headless Gamescope at 3840 x 2160 with no scale stated logging
`2.5 pixels per dp on 3840x2160: recommended`. Home and Library add rows, a set page columns,
and a page's body stops at 1280 dp. In the login session the shown screen's EDID gives the glass
([554](issues/tv-gets-the-handhelds-scale.md)). Not yet seen: the TV at its own scale and a nested Gamescope taking the desktop's scale, both on a visible
session only the player can open.

Devices (`DevicesScreen`, tabs down the side): Bluetooth (BlueZ over `busctl`: adapter on/off, a
scan held by `bluetoothctl` while the tab shows with Restart scanning, pair with trust and connect, connect, disconnect; X or a right click forgets
a paired device after a `confirm`; no PIN or passkey agent, so Just-Works pairing only),
Controllers (name, player order, battery, live held buttons, link to shortcut remapping), Audio
output (the outputs, A makes one the default) and Display (output size and rate). Volume,
brightness and the interface size point to the Guide menu.

Press counts (hidden run): the volume a step up from Home: Guide + A, A, Right = 3 (or Guide,
Right, A, Right = 4); Downloads: Guide, Down × 4, A = 6; Close game over a game: Guide, Down, A, A
= 4 (it asks first, its Close focused).

A hidden run reads Bluetooth and the backlight and changes nothing, never runs a power command,
never starts Steam and never downloads or removes a Wine runner (`host_services`,
`Arguments::startsSteam`, `WineRunners`). Tested with fakes through the
toolkit navigator: `guide_menu_controller`, `devices_controller`, `host_services`,
`bluetooth_session`, `controller_roster`, `audio_outputs`, `brightness_control`,
`shortcut_router`, `home_screen_flow`, `game_keys` (Ctrl+Tab). Verified headless (`--hidden`,
captures under `scratch/ui-toolkit/step3/frames/` at 1280x800 and 1920x1080): the Guide menu over
the home screen and over a running stand-in game, Volume landing, the Close game question, the
Power list, each page about a device reading the real adapter. The overlay's blend over a game is verified
in a headless Gamescope with a stand-in game (`docs/issues/overlay-blacks-out-game.md`).
Unverified: real power actions, scan, pairing and connect, the overlay over a real game under the
player's Gamescope, a physical pad's battery and button test, a backlight (this machine has none).

From launch until the launch ends, `gamepad::EvdevPads` holds every gamepad, including one
connected meanwhile: each
physical pad is grabbed (`EVIOCGRAB`) and the game reads one uinput Xbox 360 pad
(045e:028e) per physical pad instead, translated by `gamepad::PadTranslator` (axes
rescaled to xpad's ranges, a button d-pad as the hat, digital triggers as full
axes). Guide never reaches the game; the shell reads its controls from the same
pads, held or not. A virtual pad is ready only once udev has opened it to the user,
so a game enumerating at once can open it. While
the menu is open the virtual pads rest (held keys released, axes centred); on
resume they take up the held axes, and keys held then stay up until pressed again.
A game openSU starts gets `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x045e/0x028e`,
so SDL hides the grabbed pads. Cemu binds a Wii U controller to a pad by `<index>_<SDL GUID>`,
so a profile the player made with their own pad matches no virtual pad: before a Cemu launch,
each `controllerProfiles/controller<N>.xml` with an SDL controller is bound to the Nth virtual pad
(`0300cece5e0400008e02000010010000`, every virtual pad the same; Cemu's rule in
`library::emulator_launch_config`). Every rule writes its settings into the emulator's own files
in place and leaves them; the rest of each file stays as the player or the emulator left it. Eden, Citron and sudachi bind a
player to a pad by `engine:sdl,guid:<GUID>,port:<N>` in `qt-config.ini`, the GUID without the
name's CRC: while a launch runs each player's SDL bindings play the Nth virtual pad, player 1 (or a
connected player) without any gets a Pro Controller in Eden's positional layout, and the update
check is off (`library/yuzu_config`); verified on the player's Eden nightly with a copy of their
config (`scratch/eden-launch/after2-nightly`: presses reach Kirby Star Allies, the file comes back
byte-identical). Gaps: a profile made with a pad whose raw SDL indices differ from xpad's (a
PlayStation pad) keeps its indices on the virtual pad; changes made in Eden during an openSU
launch are dropped with the run's file (design in `docs/plans/emulator-launch-config.md` step 2).
A handheld player 1 (`player_8_` connected) plays the first virtual pad on the handheld, player 1
left off; verified with the nightly on a handheld-seeded copy (`scratch/switch-gaps/runs/eden-handheld-after`:
presses take Kirby Star Allies from "Press A" to file select through the handheld alone).
Ryujinx binds a player by `id`, `<k>-<GUID>` (the SDL GUID as a .NET Guid, the name's CRC
zeroed): while a launch runs each gamepad player's `id` is the Nth virtual pad's, a keyboard player
gets a Pro Controller in Ryujinx's default pad layout, the update prompt is off, and a version 71
`Config.json` (SDL3 builds) is migrated down to the 70 that Ryubing 1.3.3 reads (`library/ryujinx_config`);
verified with 1.3.3 on a copy of the player's config (`scratch/ryu-azahar/runs/ryujinx2`: presses
take Chocobo's Mystery Dungeon from "Press Any Button" to Select Play Mode, the file keeps the rule's
settings). A player without `Config.json` gets Ryujinx's own first-start settings with
player 1 on the virtual pad, kept as written; verified with 1.3.3 on a copy without the file
(`scratch/switch-gaps/runs/ryujinx-fresh-after`: presses take Chocobo's Mystery Dungeon to Select
Play Mode; before, `ryujinx-fresh-before`, it stayed on "Press Any Button"). Gap: a `Config.json`
newer than 71 stays the player's for the run.
Azahar binds the 3DS by `engine:sdl,guid:<GUID>,port:<k>` in `qt-config.ini`'s active profile,
SDL's full GUID: while a launch runs its SDL bindings play the first virtual pad, a keyboard-only
profile gets the standard layout in Azahar's own xpad automap, and the update check on start is
off (`library/azahar_config`); verified with Azahar 2126.2 on a copy of the player's config
(`scratch/ryu-azahar/runs/azahar`: Start and the face buttons reach Ocarina of Time 3D's title and
file select, the file comes back byte-identical).
Dolphin binds a slot by `Device = <source>/<n>/<name>`: while a launch runs each GameCube pad, Wii
Remote and per-game profile (named by `GameSettings/<ID>.ini [Controls]` in its data folder) on an
SDL pad plays `SDL/<N-1>/Xbox 360 Controller` with its mappings, a GameCube slot on the keyboard and
mouse gets a standard GameCube pad there, and the analytics prompt and the NKit warning are off
(`library/dolphin_config`); verified with the player's Dolphin 2503a on copies of their config
(`scratch/dolphin-launch/runs/dolphin-gc`: presses take Luigi's Mansion from its intro to New Game
and the mansion; `dolphin-wii`: a per-game Wii Remote profile on another pad takes DKC Returns from
its title to Select Game; every file the rule set comes back byte-identical). A Wii game's Wii
Remote 1, the player's real remote included, is emulated on the virtual pad as the game is played
(`library/wii_controls`, keyed by the disc's game id): verified on DKC Returns sideways
(`runs/wii-table`: title to a new game, shake out of the hut, the D-pad walks 1-1). Gaps: the
Nunchuk layout is seen reaching the game (title, shakes, stick) but not walking a character;
Super Mario Galaxy and Xenoblade are unproven table rows; players 2-4 get a remote only when their
slot already has one; an evdev-bound GameCube slot loses its mappings for the default.
The standalone mGBA loads the input profile named for a pad's SDL joystick name, and none of its
built-in ones matches the virtual pads' "Xbox 360 Controller": while a launch runs
`[gba.input-profile.Xbox 360 Controller]` gets each button the player's lacks from mGBA's own xpad
profile (`library/mgba_config`); verified with the downloaded 0.10.5 (`scratch/dolphin-launch/runs/mgba`:
Start leaves Kirby & the Amazing Mirror's demo for the title, the face buttons open its language menu,
`config.ini` comes back byte-identical).
PCSX2 binds a pad by SDL player index, `SDL-<n>/<input>`, which counts only the virtual pads a
launch lets SDL see: while a launch runs `[PadN]`'s SDL bindings play `SDL-<N-1>`, a DualShock 2
bound only to the keyboard (the player's pad 1) or to nothing gets PCSX2's own SDL layout, input
profiles are bound alike, and the setup wizard is off (`library/pcsx2_config`); verified on the
player's AppImage with a copy of their config (`scratch/launch-rules/runs/pcsx2`: presses take
Crash Twinsanity from its attract reel to its title menu and New Game, `PCSX2.ini` comes back
byte-identical). Gaps: a pad of another type (guitar, Jogcon) bound to the keyboard stays so; a
second binding line for one input keeps its old SDL index.
DuckStation binds a pad as PCSX2 does, `SDL-<device>/<input>`, the device a player index or a
persistent identifier: while a launch runs `[PadN]`'s SDL bindings play `SDL-<N-1>`, a digital or
analog controller bound only to the keyboard or to nothing gets DuckStation's own SDL layout, and
its launcher-shortcut question, setup wizard and update check are off (`library/duckstation_config`;
its folder is `$XDG_CONFIG_HOME/duckstation` when the session sets it, as the catalog's
`"xdgConfig"` says); verified with the downloaded build on a copy of the player's data
(`scratch/launch-rules3/runs/duckstation`, `runs/duckstation-xdg` with `XDG_CONFIG_HOME` set: Start
and A take Crash Bandicoot from its title to N. Sanity Beach, `settings.ini` comes back
byte-identical). Gaps: a desktop file pointing at another DuckStation still asks to be updated,
which no setting turns off.
A game window that stays still from its first picture reaches a remote-play guest: the host sends
the newest frame it held back while the game had not shown a window (`stream/host_video`), as
Gamescope sends a window again only when it draws again; verified with Xenia Canary's menu-bar
window (`scratch/stream-blank/runs/xenia-after`).
xemu binds a port by SDL GUID: while a launch runs every port lists the virtual pads' GUID, so pad N
takes port N and the keyboard none, and its welcome window is off (`library/xemu_config`); verified
with the downloaded 0.8.139 on a copy of the player's data (`scratch/launch-rules3/runs/xemu`: the
pad works xemu's error dialog, `xemu.toml` comes back byte-identical). Gaps: no game boots without
an Xbox BIOS, which the player lacks.
shadPS4 gives a pad a slot only when a user plays it: while a launch runs `users.json` has a user
for each of the four slots, shadPS4's own default for any the player's file lacks
(`library/shadps4_config`); verified with the player's launcher on a copy of their data seeded with
one user (`scratch/launch-rules3/runs/shadps4`: the file the launch reads is byte-identical to the
four-user one shadPS4 makes, the virtual pad registers for slot 0, the seed comes back
byte-identical). Gaps: players 2 to 4 shown registering, which needs more than one guest.
melonDS reads one SDL joystick by index, `[Instance0] JoystickID`: while a launch runs the first
instance plays joystick 0, the first virtual pad, with the player's joystick buttons or, when they
have none, the virtual pad's raw SDL codes in the DS's positional layout (`library/melonds_config`);
verified with the downloaded 1.1 (`scratch/launch-rules/runs/melonds`: Start skips Dawn of Sorrow's
intro to its title, A opens the title menu, the made `melonDS.toml` is gone after). Gaps: buttons
the player bound with a pad of another layout keep their indices on the virtual pad; a second
melonDS instance gets no pad.
RPCS3's SDL handler binds a player by name, `Device: <SDL name> <k>`: while a launch runs player N
plays `Xbox 360 Controller N` in every input profile, an SDL player with its mappings, player 1 or
a keyboard, evdev or DualShock player with RPCS3's SDL layout, and the welcome dialog is off
(`library/rpcs3_config`); verified on the player's AppImage with a copy of their config
(`scratch/launch-rules/runs/rpcs3`: Cross closes Time Crisis 4's autosave notice and the two after
it, the profile comes back byte-identical). Gaps: an evdev player's own mappings are replaced, since
RPCS3's evdev names follow directory order; a Guncon3, Move or Skateboard player gets a pad.
Tested: `pad_translator` (unit), `pads`
against real uinput pads, `handoff` passing the environment; verified headless with
a uinput pad driving the shell (`scratch/overlay-test/drive_pad.py`): B reaches the
game while playing, Guide and all menu input do not, the virtual pad is gone after.

Gaps: a Steam game gets Steam's environment, not the SDL hint; Steam Input reads
hidraw where a pad has it, which a grab does not cover (an xone pad has none, and
Steam then reads the virtual pad); a non-SDL game that enumerates every evdev pad
sees the grabbed, silent one too.

B on the launch panel of a Steam launch Steam has accepted (`docs/issues/steam-cancel-still-launches.md`)
asks Steam to drop it with `SteamClient.Apps.CancelLaunch`, as the library's Cancel does, SIGKILLs the
game's tree if it shows anyway, and keeps the panel up reading "Cancelling" until Steam's action of
the launch is over, Steam does not say the game runs and none of its processes remain (bounded by
the launch's 3 min). The panel offers nothing to press once B is in, and the launch ends with the
toast "<title> launch cancelled". Proof: `scratch/steam-cancel/` (Managed, the player's Steam,
Hamsteria Demo). Unproven: B while Steam updates the game first. Gap: a `-applaunch` Steam drops
leaves no trace in its launch record, so a cancel before any action of the launch is seen waits on
the 3 min bound.

### Installing Steam games

A on a game that is not installed offers to install it (A installs, B cancels). Steam and
Epic and GOG install. An install is of the copy asked for: the details page's Install (Epic), or
the tile's copy from its menu, which is the top copy.

### A title owned in several stores

The details page is one list in a fixed order: Play, or Install with nothing installed, then the
other ways to play (Start fresh, Play linked, Play with, Play online), Update, Download, Add to Home
and Hide game, Game settings, More. The rows there are the top copy's (`library::TitleCopies`). More
is a card over the page, left out when it would be empty: Play for each other installed copy, Update
and Game settings for the other copies, Install for each copy not installed that the page does not
already lead with, then Uninstall for each installed copy, or Remove from library. A game one store
owns has the same page, with its Uninstall on More too.
For a title two stores own a row names its copy, "Play (Epic)", "Uninstall (Steam)", and acts on it
alone; there is no current copy, a row carries its own (`ui::copyRowId`). The copies keep the order
they had when the page opened, so no row moves under a pointer; a new order shows when it opens
again. Add to Home and Hide game are the title's. The cover and title are the top copy's.
The facts are the version Play starts, with "Other versions" naming the rest, whose plays are on More. An
install or update of one of the rest is on the page while it runs. Two of one console say their dump's
tags ("PlayStation · USA").
One Game settings row serves the title, with no store in its label. Its page holds, after the
settings, Match a different game, Choose artwork and Controls, then Rename and Change file
of the player's own game, so the row exists wherever those do, also with no setting to change. What
differs by copy (Wine prefix, Copy saves, Sync saves) stands in a section headed by the store while
that copy is installed or on its way (`DownloadsBoard::installing`); a store with nothing of its own
has none, and hiding a section deletes nothing. A one-store game has those rows without a heading.
A game one store owns has the same order with plain
labels, and so does any game on a page of the player's own games or of another openSU. When a copy
from no store is what tops a title (the only one installed), it has rows too.

What goes names the copy of a title two stores own: "Uninstall the Epic copy of Hades?". A tile
carries the update arrow when any copy has an update.

Nothing is chosen or saved. A launch records last played against the copy that ran
(`ShellApp::recordLaunch`), from any button, the tile, or a guest of remote play, and the shelf is
built again, so the tile follows at once and the page's order when it next opens, on every store's
launcher page too: played from Epic, a title on Steam's page shows and plays Epic's copy. Steam's own
last played time counts, so a Steam copy played outside openSU leads from the next listing. A copy
played and since uninstalled drops under the installed ones. An older `settings.json`'s `copies` key is
ignored and goes with the next save.

A title of several stores keeps its settings, mapping, match and chosen cover under its title key
(`library::shareTitleData`, `library::dataId`), so they are the same whichever copy runs; each copy
keeps its last played time and Wine prefix. A kind of data the key has none of starts from the most
recently played copy that has some, and that copy's own entry stays in the file. A game one store
owns keeps its data under its id, unless its title holds data from when it had a second copy; a
title the stores rename falls back to its copy's own entry. A same-titled game of one store
is a title of its own and does not take the key. The Guide's Game settings are the title's too. A guest of remote play starts the
exact copy it picked from the host's list, which holds each installed copy; a LAN or remote entry
here is its own copy. A store's cloud saves stay that store's.

`app::InstallJob` is the store-neutral job (thread, latest report, licence answer);
`app::SteamInstallJob` implements it; `app::CliInstallJob` is the base of the two jobs that
drive a downloader program (`app::EpicInstallJob`, `app::GogInstallJob`, the latter described
under S007); `app::Installs` routes by store, one install at a time. The Epic job runs `legendary install <app> -y --skip-sdl`
(`launch::runStreaming`, stdin closed, stderr and stdout merged) and shows the percentage of
legendary's `= Progress:` line (`library::install_log::progress`) on the same panel and
"Installing · N%" line as Steam's; a failure shows the first ERROR/CRITICAL or
" ! Failure:" line. Its output format is legendary 0.20.35's own, from `cli.py` and
`downloader/mp/manager.py`; no game was installed on a real account to capture it live.
The Steam job drives Steam's own installer through `steam::InstallWizard`, the
same `SteamClient.Installs` calls Steam's library makes: OpenInstallWizard, then
ContinueInstall at the config step with Steam's default library folder, until the
wizard hands off. A licence agreement stops the job and a dialog asks the player
(a launch waiting on one asks the same way, issue 385, not yet seen in the product;
Accept records it with `SteamClient.Apps.MarkEulaAccepted`, Decline or B declines and
cancels the wizard); a CD key, password or sign-up step cancels with a toast. The
download is then followed through the live queue ("Installing · N%" on the panel; B
hides it and the download goes on), and the catalog is reloaded once the manifest
says installed. Measured with the real client on this machine: Spacewar (480) opened
the wizard, reached its EULA (`480_eula_0`) and cancelled cleanly
(`scratch/update-progress/live`). Steam's UI shows its own "Install" popup while the
wizard is open; whether that window takes Gamescope's focus has not been measured.
Epic titles come from Legendary; neither store is signed in on this machine.

### S008 — ROMs

ROM roots are found when `OPENSU_ROM_ROOTS` is unset: a `ROM`/`ROMs`/`roms` folder
in the home folder, `~/Emulation`, or at the top of a drive under `/mnt`,
`/media/<user>` or `/run/media/<user>` that holds a known system's folder. Systems
(`library/rom_systems`) are matched by folder name with only letters and digits
compared ("PSX CHD" is psx, "Wii U" is wiiu); a system folder holds game files or
game folders, and a folder starts its marker (Wii U `code/*.rpx`, PS4 `eboot.bin`,
PS3 `PS3_GAME/USRDIR/EBOOT.BIN`) or else its game file that is no update or DLC.
Emulators (`library/emulators`, from the catalog `assets/emulators.json`) are found
as openSU's downloaded AppImage, on PATH, as AppImages in `~/Applications`,
`~/AppImages`, `~/.local/bin`, as macOS app bundles in `/Applications` and `~/Applications`
(catalog `"macApp"`; not yet run on a Mac), or as Flatpaks; a system without one is listed, and
play names what to install or offers the download (S026). On this machine: 124 games in the
grid from `/mnt/Boy/ROM`; Dolphin (GameCube), PCSX2 (PS2) and Eden (Switch)
launched in a headless Gamescope, showed a window in 1.5–2.5 s and closed from the
Guide menu (`scratch/roms-real/smoke.py`). Cemu, RPCS3, shadPS4 and Xenia Canary
arguments come from their `--help` and are not launched yet. Not covered: PS5,
Vita `.pkg` (needs installing into Vita3K), XBLA, Amiga disk sets, Android.

### S016 — Steam client

Steam runs on the desktop's session bus. Its tray icon cannot be suppressed: `-silent` is
"tray mode only", and no tray switch or flag was found in `steam`, `steamui.so` or the UI bundle
(only `MinimizeToSysTray`). On a private `dbus-run-session` bus there is no
StatusNotifierWatcher, so Steam falls back to an XEmbed icon, which KDE's `xembedsniproxy`
re-exports on the desktop's bus as a bare item (Id `Steam`, `WindowId` set, no menu, `ItemIsMenu`
false). That was the icon that showed and ignored left and right clicks. Measured on KDE Plasma
(Wayland) with a real Steam, not signed in: private bus gave `:1.N/StatusNotifierItem` owned by
xembedsniproxy; the session bus gave Steam's own `org/ayatana/NotificationItem/steam` with a
`/Menu` object, and no proxy item. The private bus also left `xdg-desktop-portal-kde` and `ksecretd`
in the scope after Steam exited, so the scope never emptied; on the session bus it empties 5 s
after `-shutdown`. A working icon was chosen over a hidden one; its menu contents and clicks were
not exercised.

A Steam left running when openSU dies without `Client::shutdown` (killed by PID) stays in
`opensu-<pid>-steam.scope`, and its pid file made the next start Blocked. `Client::start` now ends
such scopes first (`steam::OrphanedSteam`): an active `opensu-<pid>-steam.scope` whose `<pid>` is
not a live process of the same program is stopped, through `steam -shutdown` first when the pid file
names a process inside it. Ending rather than adopting: the orphan's flags, bus and log position
are unknown, and `ProcessLauncher` owns a child it started. A Steam outside openSU is in no such scope, so
it still blocks. Only scopes of its own session family are looked at (`Client::Options::orphanFamily`,
`launch::sessionFamily` for openSU): never a live openSU's, never one of another name. The test runs
its fake scopes, of a dead pid, of a live process named `opensu` and of itself, in a family of its
own run (`opensu-test-<pid>-orphan-`), so no openSU and no other run sharing the user's systemd
manager touches them, nor it theirs; every fake ends with the test, so a failure, abort or timeout
leaves no scope and ends the ctest run at once.

Steam's downloads are read live from the client itself: Steam is started with
`-cef-enable-debugging`, which serves Chrome DevTools on 127.0.0.1:8080, and
`steam::DevTools` evaluates `SteamClient.Downloads` registrations in its
SharedJSContext once a second while Ready (`steam::DownloadQueue`). App manifests are
no use for this: during a measured BTD6 (960090) update at 44 Mbps the manifest's
byte counts and StateFlags stayed unchanged for minutes while the client reported
92% done. The queue drives three things: a launch of a game with an unfinished
download keeps the shell up with `Updating · N%` and no appearance bound (B cancels);
and the Downloads badge's progress ring fills with it.
Reproduced from a real run: BTD6 with a 2.2 GB update left an empty Gamescope
behind a hidden shell before the launch waited for it.

`steam::Client` starts `steam -silent -cef-enable-debugging` in `<session>-steam.scope`
when openSU starts, if a Steam install exists, and watches it: Initializing until a logon line
(`[Logged On` with `RecvMsgClientLogOnResponse() : processing complete`) is
appended to `$HOME/.steam/steam/logs/connection_log.txt` after the start, Failed when
the scope empties, Blocked when `$HOME/.steam/steam.pid` names a live client outside
opensu. Steam launches wait for Ready, and are refused with a named message when
Blocked or Failed. On exit it runs `steam -shutdown`, waits up to 20 s, then stops
the scope. The state shows as the Steam badge in the top bar's friends slot (S005)
and in `/state` as `steam`. Big Picture is closed through the client whenever it takes Gamescope's focus
(`steam::BigPicture`, `docs/issues/guide-opens-steam-big-picture.md`). Tested with a fake home and fake `steam`; a real Steam
has not been started by this code, and the ready marker is as measured on one
machine.

### S011 — Steam's own components

**Stopgap.** App manifests carry no tool-versus-game marker; that lives in
`appinfo.vdf` (`common/type`), which `library/steam_appinfo` now decodes but the
listing does not read yet. Components are therefore matched by the directory
names Steam installs them under, which removed 9 entries from this machine's
grid. The list drifts as Valve adds runtimes, so reading `common/type` through
`steam_appinfo` is the real fix.
### S017 — Per-game resolution and FSR

Per game, in the layered settings (Global, console, core, game) under "Resolution and upscaling":
Resolution (Full, or 5/6, 3/4, 2/3, 1/2 of the screen, keeping its shape and named by the size it
comes to: 1600 x 900, 1440 x 810, 1280 x 720, 960 x 540 on 1080p), Upscaling (Linear, AMD FSR,
NVIDIA Image Scaling, Nearest, Integer) and Sharpness for FSR and NIS, with a one-line summary.
`settings/scaling_settings` owns the keys, `app/game_presentation` applies them, beside frame
generation and through the same output and written-value cache. Outside Gamescope the
rows show with "applies in openSU's Gamescope session".

Gamescope's runtime controls, read in the fork (`src/steamcompmgr.cpp`, `handle_property_notify`):

- `GAMESCOPE_XWAYLAND_MODE_CONTROL`: four CARDINALs on the root, server index, width, height,
  allow-super-res; without the last the size is clamped to the output; sets that Xwayland's mode
  (`wlserver_set_xwayland_server_mode`), deleted again when the root already has that size. Games
  read their screen as they start, so the mode is set before the game process starts.
- `GAMESCOPE_SCALING_FILTER`: the old combined value, 0 linear, 1 nearest, 2 integer (nearest with
  the integer scaler), 3 FSR, 4 NIS. `GAMESCOPE_NEW_SCALING_FILTER` (`GamescopeUpscaleFilter`: 0
  linear, 1 nearest, 2 FSR, 3 NIS, 4 pixel, 5 SGSR) and `GAMESCOPE_NEW_SCALING_SCALER` (0 auto, 1
  integer, 2 fit, 3 fill, 4 stretch) set the two halves; openSU writes these.
- `GAMESCOPE_FSR_SHARPNESS` and `GAMESCOPE_SHARPNESS`: the same value, 0 sharpest to 20 softest,
  default 2 (`--sharpness`); used by FSR, NIS and SGSR. openSU's 0-100% is 20 - percent / 5.
- `GAMESCOPE_FSR_FEEDBACK`: written by Gamescope, 1 while FSR is the active upscaler.
- Nothing is per window: the filter applies to whatever Gamescope scales. The Deck runs Gamescope
  with `--xwayland-count 2`: Steam on server 0, games on server 1 (`STEAM_GAME_DISPLAY_0`), and
  Steam sets the mode of server 1 only. openSU runs one Xwayland, so it sets server 0's mode while a
  game runs (from launch to its end), and the screen's own size comes back afterwards.

Shown 2026-10-28 (`scratch/fsr/`, `tools/fg.py`: openSU `--hidden` in the release fork, nested on a
private headless KWin at 1920x1080, the player's data): Absolute Drift (GOG, native) at 1280 x 720
with AMD FSR 90%: the log has `games see a 1280 x 720 screen`, Gamescope `Updating mode for
xwayland server #0: 1280x720`, the game's window is 1280x720 and `GAMESCOPE_FSR_FEEDBACK` is 1.
Switching Upscaling to Linear from the quick menu applies at once (feedback 0); KWin screenshots
of FSR and Linear back to back: FSR's edges are visibly crisper. Closing the game puts back 1920 x
1080 and linear.

The stage shows a game through Gamescope's PipeWire capture; the fork's `paint_pipewire` picks
layer 0's upscaler as the display path does and composites through `vulkan_composite` when FSR, NIS
or SGSR applies (fork `10d5db2f`). Shown 2026-12-16 (`scratch/fsr284/`, Fedora, an ordinary run in
a 1920x1080 headless Gamescope): Absolute Drift at 960 x 540 with AMD FSR, launched at Sharpness 0%
and 100%; the title's "PRESS ANY BUTTON" box in openSU's frame had a mean neighbour step of 2.282
and 2.488, largest step 80 and 110, the 100% letters visibly harder-edged.

Gaps: not run in the login session or with the shell window shown, where the shell's own overlay
window sees the smaller screen while a game runs; the Deck's two-Xwayland split would keep it at
full size. A game that picks its own resolution from its settings can still ask for more (Absolute
Drift asks for "native desktop resolution"); Gamescope then fits whatever window it gets.

### S020 to S022 — Settings, install folders, volume, chords, scale

Settings: `src/app/settings_controller.*` rows per category, saved through `Preferences` into
`settings.json`; ROM and Steam root changes apply after a restart. The screens are `gpu2d::ui`
screens on the shell's `ui::ScreenStack` (`src/app/settings_screen.*`, `docs/design/ui-toolkit.md`
step 1): categories as tabs down the side, LB/RB step them from anywhere; each row kind is one
standard widget (switch flips on A, choice steps on Left/Right, A holds a slider for Left/Right and
A or B lets it go, A lists a choice's options); Emulators is headed sections with sub-pages
(Downloads, BIOS, consoles, cores, a layer's page); Remove, Clear, Reset and Disconnect ask in a
dialog; leaving with Integrations' changes not applied asks Apply, Discard or Keep editing, and
Apply says how many changes it put in force; rows set from the command line or environment say "Set by how openSU was started", never
the variable or a raw path; About shows the version; "Choose artwork" offers Y to connect
SteamGridDB when it is not connected. The mouse hovers, clicks and wheels through the same
widgets. Verified in hidden runs at 1280x800 and 1920x1080 driven over the control channel
(`POST /input`, `POST /pointer`, `/state` `screen` and `screenFocus`): every category, a choice
list, the consoles and BIOS pages, a layer page, a confirm, the Integrations leave dialog and
Apply, pointer hover, click and wheel. Gap: the layered editor's content is still `LayerSettings`'
rows (step 2). Skipped as not user-meaningful
or not safe live: window size, control channel port, emulator command overrides, 24 hour clock
(locale-derived), theme, removing a single ROM or Steam folder.

Install folders: `settings/install_folders` resolves store override, else default, else the store's
own choice. Epic passes `legendary --base-path`, GOG `gogdl --path <folder>/<id>`. Steam targets a
library through `SteamClient.InstallFolder.AddInstallFolder/GetInstallFolders` and
`Installs.SetInstallFolder(index)` in the install wizard, and only into Steam's own libraries.
Verified against the steamui JS and a fake DevTools Steam in tests, not live Steam.

Volume: `audio/volume_backend` (wpctl, pactl, read-only shadow for hidden runs) behind
`audio/system_volume`. openSU applies its own shortcuts; the desktop's media keys are observed by
polling, so one change is one step and one overlay. Missing backend
shows the install command in the Audio page.

Chords: `input/shortcuts` is the one table (defaults Shift+Tab Guide, Ctrl+Up/Down/M volume,
Guide+A quick menu, Guide+Up/Down/Left for volume on a pad), remapped on the Controls page with
conflict refusal and saved. Esc cannot be captured. Pad chords take any button as the held one and
can do the quick menu, the volume, Close game, Save state, Load state, Reset game, Devices, Downloads
and Home (`docs/issues/guide-chord-configuration.md`); Settings › Devices › Controllers › Guide chords sets
them on the button mapping's card, each chip Guide and its button, its action picked from System
functions (`docs/plans/mapping-picker-tabs.md`). One rule
(`gamepad/chord_gate`) serves the shell and the game: a chord's buttons never reach the game, and a
modifier tapped under 500 ms still reaches it as that button. Analogue triggers are L2/R2. Verified
by unit tests (uinput `pads_test` included) and a hidden run that bound Guide + B to Devices on the
page and opened Devices with it; the card (2026-12-08) by `mapping_editor_test` (Guide + B given
Devices and kept in `settings.json`, a chord moved and removed, Hold on L2, Add chord, Restore) and
a hidden run's frames of the card and Guide + B's picker.

The Install folders rows show the folder each store will use and where it comes from: the store's
override, the default folder, or the store's own (GOG `<data>/opensu/gog-games/<id>`, Epic
legendary's `[Legendary] install_dir` else `~/Games`, Steam its default library while Steam runs).
The rows and the install flows read the same `InstallFolders::resolve`.

Chord list (S034): a modifier held alone for the hold delay shows its chords (partner glyph and
action) centred on the screen until it is released, plays a chord or is let out; the gate reports
the long hold (`gamepad/chord_gate:ChordGate::tick`). While a game runs, its mapping's chords
(S033) are listed after the shell's. Over a game inside Gamescope the overlay is
passive: drawn without `STEAM_INPUT_FOCUS` and without resting the pads (`app/game_screen`).
Verified by unit tests, a hidden run (`guide 2500ms` over the control channel shows `chordHint`
after the delay, the release opens nothing) and the `chord-hint` parity scene. Unverified: the list
over a real game in Gamescope and on a real pad. Outside Gamescope it is not shown over a game
(mapping the window would take the focus).

Unverified: live Steam, real Epic and GOG installs, volume writes on a real device, pad chords on
hardware (analogue triggers, chords over a game, game chords from a mapping (S033), a replayed tap
in a polling game), the in-game X11
path outside Xvfb, media keys.

### S033 — Button mappings

`input/button_map` (what each pad button sends, game chords sending pad buttons or a shell
action), `input/mapping_scopes` (game, else its emulator, else its system, else global, on the setting
layers' `Layer`; each button and chord from the nearest level that sets it; the
Steam Input switch, global and per game), `settings/mapping_store` (`mappings.json`, atomic). At
launch the shell resolves the game's map and holds the pads with it (`app/pad_owner`): the virtual
pad is remapped, the shell's controls are not, and `opensu-retro` reads the remapped virtual pad.
Game chords follow the shell's chord rule and join the chord list. The editor opens from a game's
details page (Controls) and Settings › Devices › Controllers (global, per emulator, the Steam Input toggle)
as a controller board with a chip per button, a strip of chords, and a tile picker beside the
focused chip, moved over with gpu2d's `ui::nearestInDirection` (the toolkit's own search; a
box whose edge only touches the focused one counts as diagonal); while Steam Input has a game its
mapping is refused and the page says why. The picker is in Steam Input's tabs, LB and RB stepping
them (`app/mapping_choices`, `docs/plans/mapping-picker-tabs.md`): Controller buttons, Keyboard
keys, Frequent shortcuts (Alt+Tab, Alt+F4, Ctrl+C and the like; `input::Combo` has Alt) and, for a
chord, System functions; a tab past the popover shows the toolkit's scroll thumb and its last line
cut in half. A stick can be the game's mouse and a button a mouse button (`app/pad_mouse`,
`docs/plans/stick-as-mouse.md`). Shown 2026-12-08 in a hidden run on R5's picker (each tab, the keys with the thumb and
half line) and a new chord's (System functions). Verified
by unit tests through the shipping code (`button_map`, `mapping_store`, `mapping_editor`,
`mapping_page`, `pad_translator`, uinput `pads_test`: a remapped A reaches the virtual pad as B
and a motion node is never grabbed) and the `game-mapping`, `mapping-picker`,
`mapping-listening`, `chord-picker`, `global-mapping`, `mapping-picker-keys` and `guide-chords`
parity scenes. Gaps: a single button doing a system function (only a chord can), key outputs where
pads are not read through evdev (XTest), a screenshot action (none exists to offer), how the switch
reaches Steam (not measured against a running client), a quick menu
Controls row, and every check on hardware: a remapped real pad in a game, a Steam game reading
hidraw, gyro through the motion node, SDL HIDAPI doubled input
(`docs/issues/per-game-button-mappings.md`).

### S035 — Downloads page

One screen on the `gpu2d::ui` toolkit (`DownloadsScreen`: a card per row with its line, a progress
bar while measured and its buttons; failed rows in the error red; verified headless at both sizes
under `scratch/ui-toolkit/step3/frames/`) (Guide › Downloads, a click on the top bar's Downloads badge, or the Downloads chord
action, unbound by default) lists Steam's queue, the store install openSU runs and the emulator or
core download, with state, progress, figures and the buttons each owner allows: Pause, Resume,
Download now, Move up, Move down and Remove for Steam through `SteamClient.Downloads` (the calls
Steam's own downloads page makes), Cancel for Epic, GOG, Steam's install wizard and emulator
downloads. Ended downloads stay listed until Clear finished or until openSU quits;
Epic and GOG installs stay one at a time. `/state` lists the rows. Verified by unit tests through the shipping owners (stub
`legendary`, fake release host, fake Steam DevTools), a hidden run and the `downloads` parity
scene. Unverified: Steam's buttons against a real Steam client, a real Epic or GOG cancel, the page
over a game in Gamescope. Not done: cover art on rows, Epic and GOG bytes and time left. Details
in `docs/issues/downloads-page.md`. An uninstall (S037) is listed as Uninstalling, then
Uninstalled, with no buttons.

### S036 — Game updates

Checked when the catalog loads; openSU never updates a game by itself and a launch does not ask
first. An installed store game with an update has `Game::updateAvailable`: an arrow badge on its
tile, "Installed, update available" and an Update button after Play on its details page, and
Update after Launch in its tile menu. Update starts at once (`app::UpdateRequest`) through
`Installs::update`, which refuses as an uninstall does (ROM, not installed, running, another job)
and also with no update known, Steam not running, or a GOG game without a record.

- Epic: the installed `version` (`list-installed --json`) against `asset_infos.<platform>
  .build_version` (`list --json`), legendary's own `--check-updates` rule, from the two listings
  `library::epic` already runs. The update runs `legendary update <app> --update-only -y
  --skip-sdl` in `EpicInstallJob`.
- GOG: `gog-installs.json` records the build gogdl left (`gog::installedBuild`: `goggame-<id>.id`,
  else `.info` `buildId` for Windows; `gameinfo`'s version line for Linux, as `gogdl import`
  reads them); a record without one is read from those files at each listing. `library::gog`
  asks one request per installed game: the content system's builds for Windows (the build on no
  branch), `api.gog.com/products/<id>?expand=downloads`'s Linux installer version for Linux, as
  gogdl 1.3.1 downloads each (`gog_builds`). A failed request is logged and shows no update. The
  update runs `ContentDownload::update` for a Windows build and `gogdl update <id> --platform linux --path
  <recorded folder>` for a Linux one, in `GogInstallJob`, and records the new build.
- Steam: a manifest's StateFlags with StateUpdateRequired (2) on an installed app (this machine's
  `appmanifest_1628350.acf` reads 6 with `TargetBuildID` past `buildid`). Update asks
  `SteamClient.Downloads.ResumeAppUpdate(<app>, "0")`, as Steam's library Update button does
  (`steam::DownloadControl::moveToTop`,
  `app::SteamUpdateJob`); Steam's queue row on the Downloads page then carries it, and the job ends
  when Steam has applied it or says why Steam dropped it (issue 368, not yet seen in the product).

The Downloads page lists an Epic or GOG update as "Updating" with Cancel, like an install.
Verified by unit tests through the shipping owners (legendary 0.20.35-shaped JSON fixtures, a fake
GOG server, fixture manifests, stub `legendary` and `gogdl`, fake Steam DevTools) and the
`update-badge` and `details-update` scenes of the store run against a stand-in `legendary`.
Unverified: a real Epic, GOG or Steam update; whether Steam starts a queued update or leaves it
waiting (Steam's own library starts one with `ResumeAppUpdate`); whether GOG's Linux installer
version and `gameinfo` agree for every game. Details in `docs/issues/game-updates.md`.

### S037 — Uninstall

An installed store game's details page and tile menu offer Uninstall; it asks first in a `confirm`
dialog saying what goes ("legendary deletes the Epic copy", "deletes the GOG copy at <folder>",
"forgets the GOG copy; <folder> is kept", "Steam uninstalls the Steam copy"), its Uninstall
focused, so A, A starts it and B keeps the game. Steam's goes through `SteamClient.Installs.OpenUninstallWizard([app], true)`
and waits for the manifest to go; Epic runs `legendary uninstall <app> -y`; GOG deletes the
recorded folder only when it lies inside `<install folder>/<id>` once symlinks are resolved, then
forgets the record. No Wine prefix, shared or own, and no ROM is deleted; a ROM has no Uninstall. It is refused
while the game runs, while an install or another uninstall runs, while Steam is not running and
for a GOG game without a record. On success the catalog reloads, so the game leaves Home. The
Downloads page lists it; `/state` has `screen` `dialog` while it asks and the row's `uninstalling` state. Verified by unit
tests through the shipping owners (stub `legendary`, fake Steam DevTools, scratch GOG folders with
symlinks) and the `details-uninstall` and `downloads-uninstalling` parity scenes against a
stand-in `legendary`. Unverified: a real Steam uninstall (whether Steam raises its own confirm
dialog for `OpenUninstallWizard(..., true)`), a real Epic or GOG uninstall. Details in
`docs/issues/uninstall-games.md`.

### S038 — Windows games under Wine

A GOG or Epic install of a Windows build launches under the runner it resolves to
(`library::wine::resolve`: the game's pin, else Settings › Runners › Wine's pick, else Automatic, the first
that can run of openSU's newest GE-Proton, Steam's newest Proton, system Wine),
from `ShellApp::launch` through `WineSettings`; a launch never waits for a download. Plain Wine gets
`--wine <runner> --wine-prefix <prefix>`; a Proton build gets `--no-wine --wrapper <umu-run>` and
umu's environment (`PROTONPATH`, `WINEPREFIX`, `GAMEID`, `STORE`, `UMU_FOLDERS_PATH=<data>/wine`).
`GAMEID` picks the game's protonfixes: the umu database's id for a GOG product id or an Epic app
name (`library/umu_database`), `umu-<app id>` for an own game matched to a Steam app, else `umu-0`.
openSU applies the fix itself at each launch, from `assets/game-fixes.json` (`library/game_fixes`), and has
GE-Proton put the prefix's part in once: under `PROTON_VERB=run` Proton applies none.
umu-launcher takes the id as given and resolves nothing itself; Heroic asks `umu_api.php` per game
at launch and caches it, Lutris looks it up in a local copy of the whole database. openSU keeps a
local copy too, fetched with the GE-Proton check (start, daily, Check now; not in a hidden run)
into `<data>/wine/umu-database.json` and read with the runners, so a launch never waits for it; a
game launched before the first check runs as `umu-0`.
Every such game shares `<data dir>/wine-prefix`; a game's details page has "Wine prefix:
Shared/Own", and Own gives it `<data dir>/wine-prefixes/<store>-<id>` (`settings.json`
`ownWinePrefix`). Plain Wine never runs in a prefix Proton made (Proton links its build's DLLs
into it); it gets `<prefix>.plain-wine`, started from the saves. GE-Proton and umu-launcher are
openSU's own under `<data>/wine` (`WineRunners`): downloaded in the background while GOG or Epic
is signed in, checked daily and on Check now with their published SHA-512 / SHA-256, shown on the
Downloads page; after a check the GE-Proton builds past the newest two are removed unless a
running game, the pick or a pinned game keeps them. A hidden run starts no check, download,
removal or runner test, and Check now and Test answer "changes are off in a hidden run" (checked:
a hidden run on the player's setup, GOG signed in, logs no `checking for a newer GE-Proton` line,
where main's logged it 4 s in). Settings › Runners › Wine shows what Automatic resolves
to now and why, and lists every runner and runtime with where it lives, size and game count (a Steam game by
Steam's own choice, Valve's per-game mappings and tool aliases included), each with a page of its
games and pins. Verified (`docs/issues/ge-proton-default.md`): three real
GE-Proton releases installed and checked, the rotation, `cmd /c ver` through GE-Proton and system
Wine, and on the player's setup Nuclear Throne (Epic) under openSU's GE-Proton, under Steam's
GE-Proton while openSU's downloaded, and under system Wine in the plain-Wine twin prefix.
Unverified: a GOG game; the background update of
the shared and fumarole prefixes after a GE-Proton change (`PrefixUpdates`,
`docs/plans/wine-session-warm-up.md`), built and not yet tried.
Missing: "Use <compatibility tool>" for Steam games (writing `CompatToolMapping`), not built until
the running client's handling is measured (the card lists what).

### S045 — The player's own games

Add a game (Library, after Giveaways) offers a file, picked on the folder chooser in file mode or
typed into its Path field, then Steam's non-Steam shortcuts and Lutris's installed games not yet
imported, each source as a pick list (`ImportPicksScreen`): a switch per game, all on at first,
Select all, Deselect all, Undo of each change and Import selected, which adds only those chosen
(nothing chosen says so; Back adds nothing). A picked file is identified on a worker (`library::identify`) and shown on a confirm
card: platform, the Steam app it matched and where the title came from, the title editable; Done
adds it to `<data dir>/own-games.json` (`library::own::Records`). Entries are `own:<n>` games of
the Your games launcher, with the details page, Play, layered settings, last played, search and
Choose artwork of any game; their More adds Remove from library and Game settings Rename and Change file (only
the entry goes). A Windows `.exe` runs through `wine::prepare` in its own prefix
`<data dir>/wine-prefixes/own-<n>`. Covers need no key (`ArtworkFetcher::fetchOwn`): the matched or
exactly titled Steam app, from the CDN's plain paths else the hashed art `GetItems` names, then
`artwork::confidentMatch`'s libretro box art, then the game's own icon (`artwork/game_icon`) drawn
small and uncropped on the tile; SteamGridDB stays an optional upgrade. Match a different game offers
box art too. Shown in hidden runs on a fresh profile, integrations off, no key
(`scratch/owngames/covers.py`, `steamcover.py`): Steam's real art of app 4249140 for `DINO2.exe`, box
art from a stand-in listing for the same game with no Steam match, icons from generated PE files.
A games folder (`settings.gameFolders`, Add a game folder on Library and in Settings › Library) is
read by `library::folder::scan` on every listing, nothing kept: each game is `own:folder-<hash of its
path>`, so hiding it and its cover outlive the scan, and a deleted file takes its game with it.
Shown in a hidden run (`scratch/owngames/folder.py`): the tile and the Settings row, a folder of
programs, `.desktop` entries and tools listing only the games, a game deleted and another added
between two reads, no Rename, Change file or Remove on their details. `.lnk` parsing is portable
(`library/shell_link`) and a generated shortcut went through Add a game in the same way; a real
Windows run of the `.lnk` and `.url` scan is CI's `game_folder` test only.
Verified on the player's setup (`docs/issues/own-games.md`): the eight games in `/mnt/Boy/Games`
identified, six with their Steam app and cover, two by folder name; Little Kitty, Big City under
GE-Proton and Nebula Reset (AppImage) to their windows; 12 Steam shortcuts and 9 Lutris games
imported; from the player's 9 Lutris games, Deselect all, three switched on and Undo imported the
two left chosen (hidden run on a profile with no imports, Lutris's data as it is); Remove from
library. A Lutris game is the Steam app Lutris knows it as (its Steam service id or the umu `GAMEID` in
its config, `lutris_games`), so its cover, SteamGridDB lookup and Proton fixes follow the
right game; a fitted SteamGridDB cover is kept with the lookup it was found by
(`fitted/<id>.for`) and fitted again when the lookup changes. Seen on the player's Resident Evil 4
Remake (Lutris `GAMEID: '2050650'`): before, SteamGridDB's first title match gave the 2005 game's
cover; now the remake's Steam portrait (hidden run, the player's files, a copy of the cache).
SteamGridDB art for own games seen in a hidden run. Match a different game (details, and X in
Choose artwork) lists the Steam apps Steam's store finds for the title, dropping its last words
while it finds none ("Resident Evil 4 Remake" finds nothing, "Resident Evil 4" eight apps), or a
typed name, each with its Steam cover and release year; A keeps the app as the game's `match`
setting (`library/match_pick`), and the cover (`artwork/own/<n>-<app>.jpg`), the fitted
SteamGridDB cover and the umu GAMEID follow it. Seen on the player's Resident Evil 4 Remake:
matched to Resident Evil 4 (2005), app 254700, its cover and fitted cover became the 2005 game's,
then matched back from Choose artwork. Store games are matched the same way, their cover kept as
`artwork/<store>/<id>-<app>.jpg`: the player's GOG Amnesia: The Dark Descent went from GOG's
cover to Steam app 57300's. A ROM of a system libretro-thumbnails has is matched to one of its
system's box art titles that holds every word of its title; the box art and the SteamGridDB
lookup (the matched name's title) follow it: the player's PlayStation Crash Bandicoot - Warped
(USA) matched to Crash Bandicoot 3 - Warped (Europe) took the PAL box on its details and tile
(hidden runs, the player's files). A regional variant of the same title on a system whose tiles
show a fitted SteamGridDB cover (SNES) keeps that cover, since SteamGridDB knows the game by its
title. An imported Lutris game is written down whole (plan 621), entries from before at the next listing, and so is how
each `.exe` Lutris had starts in a games folder; nothing of Lutris is read after that, and all run in the prefix with
their saves under openSU's runner. ELDEN RING reached its title screen from the tablet, sound on the remote sink,
while its start was still read from Lutris. Unverified: a game started from its kept record; a Steam-shortcut entry.

Every toolkit `TextField` pastes (`gpu2d::ui`): Ctrl+V, Command+V, Shift+Insert, a right click or
long press, the regular grid's Paste key and A on the daisy wheel with no petal picked, trimmed of
the space and line ends around it, first line only; the path field takes a paste whole
(`PathEditor::paste`, `ui::typedPath`: Copy as path's quotes, either slash). Nothing read the
clipboard before. The regular grid gained `:` and `\`, without which a pad could not type a Windows
path. Seen in a hidden run through the real clipboard (`/clipboard`, then `/key ctrl+v`): a quoted
backslashed path with a CRLF into the chooser, identified, and a stand-in key into the SteamGridDB
card by Ctrl+V and by a right click, shown as dots and absent from the log.

Settings › Library lists each added ROM folder with Remove (`app::RomFolderSettings`, confirm
first). It forgets the folder only: Home choices, play history, hidden marks and per-game layers
stay keyed by `rom:<path>`, saves by the ROM's stem, and the same path added again finds them.
`Settings::findRomFolders` goes off with the last folder, so an emptied list reads no folders
instead of discovering one back; Find ROM folders automatically turns it on. Seen in hidden runs
(2026-11-06, `scratch/rom-folder-remove/`, each restart fed the settings file the run before saved,
as a hidden run deletes its copy): two folders by pad, the Game Boy and SNES tiles and a game added
to Home gone 55 ms after Remove, the NES tile kept, still gone after a restart, ROM files, a `.srm`,
`lastPlayed`, `home` and `game-settings.json` unchanged, and all back once the folder was added
through the chooser; a folder deleted from disk by touch (`POST /pointer` `tap X Y`, SDL's touch
mouse events); the last folder, a `ROMs` that discovery would find, leaving 0 games through a
restart. A forgotten `content://` tree's persisted grant is released unless another setting names
it (`DocumentTree.release`): compiled for Android and covered with a stand-in tree, not yet run on a
device. A tap on the read-only ROM folders row reaches no widget (`hitTest` takes only focusable or
pressable ones): 21 finger taps across it moved nothing. The tablet's Sort by change at 12:13 on
2026-11-06 had no frame of Sort by before the tap, while other agents shared the tablet.

A game file directly in a ROM root is placed by an extension only one console uses
(`RomSystem::loose`, `roms::readRoot`); a loose `.iso`, `.chd`, `.cue`, `.rvz` or `.zip` is left
out and counted, as `dump_info` reads only a Wii disc's header. Adding a folder that holds no games
says so and where they go; one with discs left out says how many need a console folder
(`docs/issues/rom-folder-loose-files.md`; a loose `.gbc` listed and played on the tablet on 2026-12-25). Seen in a hidden run on 2026-11-11 by pad
(`scratch/rom-loose/`): a folder of `.gba`, `.gb`, `.nes` and `.sfc` files gave four console tiles
on Home, an empty folder the no-games toast, wrapped onto three lines. Unverified: the tablet.

Add a game is a row of the page Library's Add tile opens (`app::LibraryAdditions`): Add a ROM
folder opens Settings' own folder flow (Android's folder picker there) and the library reads the
folder at once; Steam, Epic, GOG, emulators, plugins and LAN each open that switch in Settings ›
Integrations and leave the page once on. Seen in hidden runs by pad (Set up Steam to its switch, Set up
LAN gone after LAN was turned on) and by touch (a ROM folder added through the chooser, its NES
tile at once). Import from a PC on your network shows while LAN is on and opens Settings › Network › LAN
with the one paired host's ROMs page over it, Import ROMs from when several are paired, the LAN
page alone when none is; seen with three hidden openSUs by pad (`scratch/lantile/proof/`): no
pairing to Settings › Network › LAN, Den paired to ROMs on Den and a Game Boy game imported with the source's
SHA-256, Den and Loft paired to Import ROMs from. Unverified: the Android flow on a device.

### S026 — Emulator downloads

`assets/emulators.json` is the one catalog (`library/emulator_catalog`): detection and downloads
read it. Emulators with an official AppImage on their own release page carry a `release`: Cemu,
Eden (Forgejo, `stable.eden-emu.dev`), Ryujinx (Forgejo, `git.ryujinx.app`), Citron
(`citron-neo/CI` `nightly-linux`), PCSX2, RPCS3, DuckStation, PPSSPP, Azahar, mGBA, xemu, Xenia
Canary, and shadPS4 and melonDS, whose AppImage is taken out of the release's zip (`"member"`).
Dolphin (Flatpak repositories only) and sudachi (no reachable official release) are detected
only. No BIOS, keys or firmware are linked.

A download (`app/emulator_downloads`, `library/emulator_release`) goes to
`<data>/opensu/emulators/<id>/<asset id>/` through `net::WebClient`, is checked against the GitHub
asset digest and refused on a mismatch; without a digest (mGBA, Eden, Ryujinx) only HTTPS from
the project's own host is accepted and the size and SHA-256 seen are recorded. The version in use
changes when `installed.json` is rewritten after the new file is verified; old versions go after
that. The update check runs at start and daily while openSU downloaded something, and when asked
in Settings › Runners › Emulators; it installs nothing. Each update it finds is a row on Downloads
(`update:<id>`, "Update available", the two versions) whose Update button starts the download.
An AppImage whose runtime links libfuse2 is refused with the distribution's install command when
libfuse2 is missing; every AppImage needs `/dev/fuse` and `fusermount`.
`--appimage-extract-and-run` is not used.

Verified: tests through the shipping code against a fake release host (digest match and mismatch,
update kept apart until verified, cancel, remove, catalog parsing, merge with detected installs);
mGBA 0.10.5 downloaded from GitHub in a hidden openSU with scratch XDG dirs, from the ROM's
details page, then removed from Settings › Runners › Emulators. A real update (`scratch/emu-update/proof/`,
a hidden openSU under a headless Gamescope with scratch XDG dirs, Eden v0.2.0 planted as openSU's
download): the start-up check listed `update:eden` "Update available · v0.2.0 to v0.2.1" on
Downloads and "Update to v0.2.1" in Settings › Runners › Emulators › Emulators and cores; Update on Downloads
downloaded v0.2.1 into `eden/4770/` while `installed.json` still named `4184`, then switched and
removed `4184`; the next launch of a Switch game ran `eden/4770/Eden-Linux-v0.2.1-…AppImage -f -g
<rom>`. Zipped releases (shadPS4, melonDS) are verified through the shipping code against a fake
host and the real zips' contents. Unverified: a real download of Ryujinx, Citron, shadPS4,
melonDS or Xenia Canary, versions of packaged emulators (not shown).

### S031 — Built-in emulator cores

A catalog entry with `"core"` is a built-in emulator (`library/emulator_catalog`): mGBA (GB, GBC,
GBA), Gambatte (GB, GBC), Snes9x, Mesen, PCSX ReARMed, Beetle PSX HW and SwanStation (PlayStation),
Mupen64Plus-Next and ParaLLEl N64 (Nintendo 64), PPSSPP (PSP), Flycast (Dreamcast, a system added
for it), melonDS DS (Nintendo DS), PCSX2 (PS2), Azahar (3DS), Dolphin (GameCube, Wii), and for Arcade FinalBurn Neo, MAME 2003-Plus, MAME 2010 and MAME
(current), listed after the standalone emulators so a system's automatic
emulator does not change where one is installed. Since 2026-12-23 also Genesis Plus GX (Master System,
Mega Drive, Sega CD, Game Gear), PicoDrive (the same and 32X), Beetle PCE (PC Engine), Beetle NeoPop
(Neo Geo Pocket), Beetle WonderSwan, Stella (Atari 2600), ProSystem (Atari 7800) and Handy (Atari
Lynx), each system new (`docs/issues/more-libretro-cores.md`). A core is found in
`<data>/opensu/cores/` (openSU's, with a `<core>.json` record), then `~/.config/retroarch/cores`,
`/usr/lib64/libretro`, `/usr/lib/libretro`, `/usr/lib/x86_64-linux-gnu/libretro`
(`library/libretro_cores`); the emulator is installed when its core is found and runs as
`opensu-retro --core <core> [--hidden] --saves <data>/opensu/saves/profiles/<profile>/<system> [--option <key>=<value>]... <rom>` (`--hidden` when the shell is; the options are the catalog's `"coreOptions"`, a GPU core's Vulkan renderer), which cannot start, with the reason, when `opensu-retro` is not
beside `opensu`. Downloads use the Settings › Runners › Emulators and details page paths of S026: the
buildbot's `.index-extended` is read, the zip is fetched with every hop on the buildbot's origin,
its one `.so` is checked against the listed CRC-32, which is the library's and not the zip's
(corruption, not a compromised host), written whole, then the record; the update check compares the listed CRC-32 with the record's.

Verified: tests through the shipping code against a fake buildbot (listing parse, lookup order,
CRC-32 match and mismatch, off-host redirect and off-host listing refused with nothing kept, an
on-host redirect followed, cancel, update detection and update, removal, LaunchSpec shape, the
ROM's emulator options, the details page Download then Play, Settings source, update and two-press
Remove). Every launch carries `OPENSU_RETRO_CONTROL` (S032). A hidden shell launched Kirby & the
Amazing Mirror from `/mnt/Boy/ROM/GBA/` on the mGBA core through `opensu-retro --hidden` (its
`/proc/<pid>/cmdline`, no `/dev/input` or sound fds) and closed it from the quick menu
(`scratch/retro-hidden/`). Unverified: a real buildbot download.

Arcade romsets: each arcade core names its ROM-set listing in the catalog (`"romsets"`: FinalBurn
Neo's arcade and Neo Geo datafiles and MAME 2003-Plus's and MAME 2010's `-listxml` from their
libretro repositories, current MAME's from the `mame*lx.zip` of mamedev's latest release, SHA-256
checked). They are fetched over HTTPS, kept under `<cache>/romsets/<id>.tsv` and fetched again
after 30 days (`library/romset_dats`). Each arcade zip's central directory is matched against
every listing, the parent's, BIOS's and devices' zips in the same folder counting, the default
BIOS choice only, disks as `<set>/<disk>.chd`; verdicts are kept in `<cache>/romsets/matches.json`
by the size and modification time of every file looked at (`library/romset_match`). The game runs
on the search's pick when it matches, else the first matching core installed, else the first
matching core is offered for download; with none the game is listed, cannot start ("No arcade
core matches this romset") and the details page names the nearest core and the files it lacks. A
system's emulator pick gives way to a matching core; a game's own pick does not. The details page's
rows go beside the buttons when they do not fit above them.

Older romsets are rebuilt at launch into the zip a stock core's listing asks for
(`library/romset_convert`); armwar, avspu and sfiii3n run that way on the buildbot's FinalBurn Neo,
shown on 2026-11-06 in a hidden shell, not on Android (`docs/issues/more-libretro-cores.md`).

Verified (arcade, 2026-10-20, `scratch/arcade/`): unit tests (`romset_match_test`: datafile and
`-listxml` parsing, the line format round trip, parent, renamed member, BIOS choice, device of a
device, disk, kept verdicts invalidated by a parent zip appearing and by a new listing, the pick
and the no-match text; `game_details_test`, `emulator_catalog_test`, `zip_archive_test`). A hidden
shell with `OPENSU_ROM_ROOTS=/mnt/Boy/ROM` fetched the four listings (8,456, 5,409, 8,833 and
50,368 sets) and logged `romset armwar: MAME 2010 (built-in) matches` and `romset avspu: MAME 2010
(built-in) matches`, the others lacking `armwar.key` (FinalBurn Neo, MAME 2003-Plus) and
`armwar.key, dl-1425.bin` (MAME), and for avspu the 1 MB `avp.14m`-`avp.20m` of the later sets. The
details page Download fetched MAME 2010 into the scratch data dir; avspu and armwar ran on it
(`/status` frame counts rising about 59.6 a second) and closed from the quick menu
(`final-avspu-details.png`, `final-armwar-details.png`, `final-armwar-status.txt`,
`avspu-runner-frame.png`, `armwar-runner-frame.png`). A copy of avspu named `avsp.zip` showed "No
arcade core matches this romset" with "MAME 2010 (built-in) lacks 2 of 15 files: avpe.03d,
avpe.04d" and refused Play with that toast (`final-avsp-play-refused.png`). Overridden per game,
FinalBurn Neo, MAME 2003-Plus and MAME (a 416 MB core) downloaded and loaded armwar in the runner:
FinalBurn Neo loaded and showed its error screen for the missing `armwar.key`, frames counting
(`scratch/fbneo-crash/after/armwar-f300.png`), MAME 2003-Plus refused `armwar.key` and MAME
`armwar.key`, `dl-1425.bin`, the files the match named. Unverified: a romset that matches MAME
2003-Plus or current MAME alone running to gameplay (none in the player's folder).

Verified (FB Alpha 2012, 2026-11-06, `scratch/legacy-arcade/p/`, empty data dir,
`OPENSU_ROM_ROOTS=/mnt/Boy/ROM`, hidden shell on `build/agent`): the listing fetched ("3159 romsets
listed"); armwar's details read "FB Alpha 2012 (built-in) · not installed · romset matches ·
Automatic (romset)" and "Matches FB Alpha 2012 (built-in), MAME 2010 (built-in)"; Download fetched the
core from the buildbot; Play logged `core FB Alpha 2012 v0.2.97.29 0ce3153`. Frames by eye: the
intro (`g1`), MAIN-CONTROL SYSTEM OK (`g3`), attract art (`g4`), two coins and Start to SELECT PLAYER
(`h2-start`), the cursor moved to GRAY, a state saved at TIME 08 and loaded at TIME 03 back to 08
(`i2-later`, `i3-loaded`), then the first briefing (`i4-play`). avspu ran the same way to play
(`m1`). Save and close left `<rom>.resume` and a 128-byte `<rom>.nv`; a first try refused the resume
in the next run, since fixed in `Core::unserialize`, and avspu then logged `resumed from` (`m2`). With
MAME 2010 installed and FB Alpha 2012 not (`scratch/legacy-arcade/q/`), armwar stays on MAME 2010.

Verified (Neo Geo and CPS3 sets, 2026-11-06, `scratch/legacy-arcade/r/`, same setup): the log named
mslug3, mslug5 and neogeo as matching FinalBurn Neo, FB Alpha 2012, MAME 2010 and MAME, and sfiii3n
as matching MAME 2010 alone. mslug3 on FinalBurn Neo reached attract (`m2`), then coin and Start to
play (`m5`), logged `core FinalBurn Neo v1.0.0.03`. sfiii3n on MAME 2010 ran its attract (`s6`), then
coin and Start to Player Select (`s7`), logged `core MAME 2010 0.139`. With the Arcade pick on FB
Alpha 2012, mslug3 (`m6`) loaded through `neogeo.zip` and mslug5 (`m7`) through its own zip, to
attract. armwar stayed on FB Alpha 2012 with FinalBurn Neo and MAME 2010 installed (`w3-7`).
`neogeo.zip` then showed as a game and Play reached FinalBurn Neo's not-working screen (`n4`), since
left out of the scan. Unverified:
a picked Android folder, a set leaning on a parent or BIOS zip on the tablet, a vertical game.

Verified (BIOS zip, Emulator row, Guide hold, 2026-11-06, `scratch/legacy-arcade/t/`, same setup): the
Arcade shelf listed armwar, avspu, mslug3, mslug5 and sfiii3n, no `neogeo`, and mslug3 still loaded
through `neogeo.zip`. The Emulator row on mslug3's This game tab is the ninth, eight presses from the
top (`g1`); one Right set FinalBurn Neo (`g2`), Play then toasted "FinalBurn Neo (built-in) is not
installed" and the details page's Download row installed it and refreshed in place (`h3`). A details
page held open through the listings went from "Checking romset…" to its verdict (`e0`, `e1`). The Guide
holds the game: `/status` went 1307, then 1312 four times over four seconds, and 1405, 1469, 1532 after
B (`[guide] the game is held`, `[retro] the game holds under the Guide`, `[retro] the game goes on`);
the runner's `/frame.png` kept the picture (`i2`) and `/status` answered throughout. A on Resume let it
go; a page opened from the Guide kept it held; Save state wrote `mslug3.state` with the frame still at
2504; Save and close wrote `mslug3.resume` and the run ended at `ran 2504 frames`, `sound: 42 ms played
as silence` over about 30 s held. The next launch logged `resumed from` and counted frames, and Close
game from the Guide ended it. Unverified: the hold, the crash toast and the BIOS rule on Android; the
hold refused in a netplay session in the running product (`holdStopsTheFrames` and the 409 route only).

The listings download off the library scan (`library/romset_lists`): arcade games are listed at
once, a game with no match yet while a listing downloads shows "Checking romset…" and its Play says
the lists are downloading, each listing is a Downloads page row ("Romset list · <core>", bytes and
percent, then Finished with its size or Failed with the reason and when it is tried again), each
end is toasted and the catalog is read again. Verified (2026-10-20, `scratch/romset-downloads/`,
empty cache, `OPENSU_ROM_ROOTS=/mnt/Boy/ROM`, hidden shell): the first catalog (87 games) logged all
eight armwar/avspu verdicts `pending` while FinalBurn Neo's list downloaded; the Library showed the
Arcade folder while MAME 2010's list was at 37 % (`02-…`); armwar's details read "Checking romset…"
and Play toasted the reason (`10-…`, `11-…`); the page showed MAME 2003-Plus at 55 % then 77 % of
22.6 MB with the rest queued (`12-…`, `13-…`) and all four finished (17.1, 22.6, 43.4, 19.7 MB,
`09-…`, `14-…`); armwar then read "Matches MAME 2010 (built-in)" (`04-…`, `15-…`), played on MAME
2010 (`armwar-runner-status.txt`, runner frames 1470, 1589, 1709 two seconds apart) and closed from
the quick menu ("armwar closed"). Tests: `romset_match_test` (`RomsetLists` against a loopback
host, pending verdicts), `downloads_board_test`, `downloads_controller_test`, `web_client_test`.
Gap: the toast's text draws very small (also in the earlier `scratch/arcade/` frames).

Nintendo DS (2026-10-21, `scratch/nds/evidence/`, hidden shell, `OPENSU_ROM_ROOTS=/mnt/Boy/ROM`):
the Nintendo DS shelf listed the four Castlevania ROMs (`shell-02-nds-shelf.png`); the details page
downloaded melonDS DS into the scratch data dir (`melondsds_libretro 2026-10-20 installed … (CRC-32
78c08a1d)`, `shell-05-core-installed.png`); Dawn of Sorrow ran on `opensu-retro --hidden` (`/status`
frame 155, 276, 397 two seconds apart, `shell-06-runner-status.txt`) and closed from the quick menu
("Castlevania - Dawn of Sorrow closed", an 8 KB `.srm`). The core needs no BIOS or firmware files
(FreeBIOS and its built-in firmware) and never asks for a hardware renderer. Touch on a pad: the
right stick and R2 opened Delete Data from the save menu, the same run without R2 did not
(`touch-1-…`, `touch-2-…`, `touch-3-…`). Details in `docs/issues/more-libretro-cores.md`.
Unverified: a DS game with a real pad under Gamescope; mouse touch is missing (the runner takes no
mouse).

BIOS (`docs/issues/bios-provisioning.md`): verified 2026-10-21 in a hidden shell on a scratch data
dir (`scratch/bios/proof/`). PCSX ReARMed downloaded through Settings came with its core info. The
PlayStation BIOS row read "HLE built in" with four files Missing, and "Your BIOS file
scph5501.bin" once a file was there. Tekken 3 started from the shell logged `found US BIOS file`
with the file and `HLE BIOS initialized.` without it. HLE brought all 19 of the player's PS1 games
to a title, menu, intro or demo. A file PCSX ReARMed takes by scanning the folder is named too:
`openbios.bin` read "Your BIOS file openbios.bin", "In use · US", and the core logged loading it.
The PS3 system software extraction is not built and waits for a game HLE fails.

### S032 — The libretro runner

Phase 3, GPU cores (2026-10-21, `scratch/gpu-cores/proof/`, each run's command, log and frame;
buildbot cores of 2026-10-20/21 with the catalog's core options, `tools/prove.py` beside it):
`retro/hardware_render` answers `SET_HW_RENDER` for Vulkan (OpenGL, GLES and Direct3D refused by
name), the preferred context (Vulkan), the context negotiation interface (version 2) and
`GET_HW_RENDER_INTERFACE`; `retro/vulkan_device` makes the instance and device through the core's
`create_instance` and `create_device2`/`create_device` with the runner's extensions and validation
added; the core's image is drawn by the same compositor as a software frame (design §4 GPU cores).
Verified hidden with validation on, 0 validation errors and warnings each, the device made by the
core on the RX 6700 XT: Beetle PSX HW (`hardware_vk`) Crash Bandicoot to the Naughty Dog logo at
frame 2400, Mupen64Plus-Next (ParaLLEl-RDP, ParaLLEl-RSP) Ocarina of Time to the title at 1500,
ParaLLEl N64 Majora's Mask's intro at 1500, SwanStation (Vulkan) Crash Bandicoot 2's intro at 2400
(`sheet-cores.png`; the PlayStation cores on the OpenBIOS image copied as `scph5501.bin` in a
scratch system folder, Beetle warning its SHA-1 is not Sony's). Integer scale on with scanlines
and with crt-lottes over Mupen64Plus-Next's frame: its frame drawn 960 × 720 at (160, 40), a
whole multiple of its height where integer off fills the 800 rows, with scanlines and with
crt-lottes over it (`sheet-integer-filters.png`). Mupen64Plus-Next by default asks for OpenGL core 3.3 and fails to load
with "it asks for OpenGL core 3.3, and openSU draws with Vulkan only" (`mupen-default-gl-refused.log`). Save
state at frame 706, a second run loading it at 1413 shows the frame-706 picture, a third run
without the load shows the title; each closed by SIGTERM with exit 0 after `context_destroy`
(`state/`, lost with the `gpu-cores` worktree and not regenerated). From a hidden shell (also lost): Majora's Mask's details page downloaded Mupen64Plus-Next
(`shell/06-core-installed.png`), Play started `opensu-retro --hidden … --option
mupen64plus-rdp-plugin=parallel --option mupen64plus-rsp-plugin=parallel` (`08-runner-args.txt`),
`/status` frames 1673, 1794, 1914 two seconds apart, the quick menu's Save state and Load state
toasted "State saved" and "State loaded" (`11-…`, `12-…`) and Close game ended it ("… closed").
Shader presets over a GPU core's image (`sheet-royale.png`, validation on, 0 errors and
warnings): Mupen64Plus-Next Ocarina of Time at 1500 plain (`mupen-oot-f1500.png`) and with
crt-royale (`mupen-royale-f1500.png`, mask and bloom over the title), Beetle PSX HW with crt-royale
at 2400 (`beetle-royale-f2400.png`), mGBA Kirby with crt-royale at 900 (`mgba-royale-f900.png`).
All four GPU cores hand over `SHADER_READ_ONLY_OPTIMAL` `R8G8B8A8_UNORM` images, so the chain
reads them in place. Unverified: PPSSPP and Flycast (no PSP or Dreamcast games here), a real
PlayStation BIOS, a visible window and swapchain with a GPU core, a core using
`set_command_buffers`, another queue family, or a `GENERAL` image (the copy into the frame texture
before a preset).
The shell's Close game stops the scope with SIGTERM (S015), so a GPU core closed from the menu
writes save RAM and gets `context_destroy` before it exits (`scratch/close-game/runs/after-mupen/`).

`opensu-retro` (`src/retro/`, design in `docs/design/libretro.md`) loads one core, answers its
environment (directories, pixel formats, core option defaults v0 to v2, log, geometry and timing),
runs it at its rate on a clock, draws its frame with Vulkan in an SDL window placed and sampled by
the launch's video settings (S040), plays its
sound at 48 kHz through a resampling ring with ±0.5 % rate control, reads every pad without grabbing
(the shell's virtual pad included) and the keyboard, and keeps save RAM in `<saves>/<rom>.srm`,
written atomically when it changes and at exit. Phase 2: with `OPENSU_RETRO_CONTROL` set (the shell
sets it for every launch) it serves `/status`, `/state/save`, `/state/load` and `/reset` on a free
loopback port announced in that file, runs each command between frames, keeps one state slot
`<saves>/<rom>.state`, and leaves a load failure in the file (`retro/control_server`,
`retro/save_state`). The quick menu shows Save state, Load state and Reset game for such a game
(`app/retro_session`, `app/quick_menu_controller`); a game in a `ProcessLauncher` that dies by a signal
other than TERM, KILL, INT or HUP is toasted as crashed, by name, and a runner's load failure by its
reason (`launch/handoff` `Hooks::ended`, `app/game_end`). A game's button mapping (S033) reaches
the runner through the shell's virtual pad, so `retro/joypad` keeps one fixed table.

Verified: unit tests through the shipping code (pixel formats, rate control against a device 0.3 %
fast and slow, the joypad mapping, save RAM round trip, failed writes, a smaller save loaded into the RAM's start and a larger or
unreadable one refused untouched, every answered
and a refused environment command, a fake core through `Core`), and `runner_test` running the real
binary hidden with Vulkan validation on: the fake core's RGB565 bars letterboxed in the frame PNG,
its `.srm` continued across two runs, exit 2 for a missing core or ROM, a crashing core killing only
the runner by SIGSEGV; the control file with pid and port, `/status`, 404 for a load before any save,
a save writing the `.state`, a later load undoing the frames between (the `.srm`'s count), reset,
409 with the reason from a core that cannot serialize, SIGTERM removing the file, a missing ROM
leaving `{"error"}`. `retro_session_test` and `quick_menu_controller_test` against a fake runner
(rows, disabled Load state, two presses, refusals), `handoff_test` (a scope process killing itself
with SIGSEGV reported as 139, a clean exit as 0, a force-close not at all), `game_end_test`
(wording). By hand, hidden: the buildbot's mGBA core with Kirby & the Amazing Mirror answered
`/status`, 404 before a save, wrote a 430 KB `.state`, loaded it and reset, and removed its control
file at exit. By hand: the buildbot's mGBA core (its listed CRC-32, which is the extracted
`.so`'s, matched) ran Kirby & the Amazing Mirror hidden for 600 frames with no validation errors; the
frame PNG shows the title screen letterboxed 3:2 and the 32 KiB `.srm` was written. The fake core's run
also passes on lavapipe with validation.

Unverified: a visible window under Gamescope with sound on a device, a real pad and the shell's
virtual pad driving a game. Both sticks reach cores as `RETRO_DEVICE_ANALOG` from the pads and from the control
channel's `POST /input` pad (Dawn of Sorrow's touch cursor moved by the right stick, S031).
Missing: ports beyond the first, a mouse (`RETRO_DEVICE_POINTER`), core option changes. Unverified: the quick menu's
state rows over a real game in Gamescope, and the crash toast after a real crash from the shell.
Control requests run on the shell's loop, so a runner that stops answering holds the shell for up to
5 s (the loopback client's socket timeout).

### S027 — Steam libraries

Settings › Steam libraries (`app/steam_library_settings`, `steam/libraries`) lists Steam's
libraries through `SteamClient.InstallFolder.GetInstallFolders`: path, free space, games, size,
the default. Add uses `AddInstallFolder`, make default `SetDefaultInstallFolder(index)`, remove
`RemoveInstallFolder(index)`, refused for Steam's own library and for one that holds games, as
Steam's own UI does. Steam also exposes `MoveInstallFolderForApp`, `SetFolderLabel`,
`RepairInstallFolder` and `RefreshFolders`; moving games is not offered. Without a running Steam
the page lists `libraryfolders.vdf` read-only and says Steam is not running. Verified against a
fake DevTools Steam in tests; not against a live Steam.

### S028 — Plugins: Lua, program plugins and Eden play time

`src/plugin/` runs sandboxed Lua 5.4 plugins (`docs/design/lua-plugins.md`): one state per plugin
on its own worker, I/O on a shared pool, memory, instruction and run-time limits, three faults in a
row stop a plugin. API v1 has play-time sources and emulator game lists. Settings › System › Plugins turns
plugins on and off; a user plugin asks for consent through `confirm` first. The bundled
`eden-playtime` reads `playtime.bin` and Eden's game-list cache.

Verified: tests through the shipping host (sandbox escapes, limits, faults, read-path and HTTP
refusals, the shipped Eden plugin against fixture files, the merge, the consent flow); a `--hidden`
run with scratch `XDG_CONFIG_HOME` and `XDG_DATA_HOME` and Eden's real data reachable read-only
logged "play time for 11 of 27 Switch games", and Super Mario Odyssey's details page showed
"Play time 4 h 45 min" (17145 s). Settings › System › Plugins rendered with the plugin on, its state and
its read paths.

Gaps: Eden's game-list cache stores program IDs with no file paths, and titles only for NAND
installs, so a Switch dump without a `[0100…]` tag in its name gets no play time (5 of the 16
games Eden has time for on this machine: Mario Kart 8 Deluxe among them). The fix is reading the ID
from the dump (NSP ticket names in the PFS0 header). Unverified: Flatpak Eden paths, HTTP against a
real server (tests use a loopback host), a user plugin's consent flow on screen, and a C-side
pattern stall (it would wedge only that plugin's worker). Settings › System › Plugins notes are truncated at
the row width.

Program plugins (`src/plugin/program/`, `docs/design/plugin-programs.md`; Linux, built for macOS too, written for Windows and never built there): a
folder with a `plugin.json` in `plugins/` of the data folder is listed with the Lua ones, off until the player
accepts that it runs with their full rights. Its games get a tile in Library, install with progress, a stop and
its questions (choices and files, a file with known hashes taken from the library first), start and uninstall.

Verified: `program_plugins` and `plugin_installs` run the SDK's example and a plugin that hangs, dies or talks
nonsense through the shipping code; in a hidden openSU (`tools.plugin_run`) the example was turned on
after its question and listed, and both games were installed (Ferry with its file and its language), started,
closed and uninstalled. The Library, Steam, Epic, ROM and added-game tiles are as they were
before sources became descriptors (hidden runs of both builds side by side; GOG needs a sign-in and was not shown).

The recomp plugin (550, a repository of its own) went through install, play, update and uninstall in a hidden openSU
with a made-up recomp (`tools.plugin_run --recomps`); no developer's recomp was run.

The Epic plugin (`plugins/epic/`, plan 82) signs the player in on Epic's page in openSU's browser and lists the games
the account owns, with their pictures; the sign-in stays in the plugin's folder. Shown in a hidden openSU with a made-up
Epic (`tools.plugin_run --epic`, `epic_plugin`, `plugin_accounts`). It installs, updates and uninstalls them from Epic's
own manifests and chunks into its folder, and openSU starts them with the player's Wine or Proton, signed in through a
code Epic gives per start. Not tried with a real account, and no game was started; no cloud saves, no installer a game
wants first, so openSU's own Epic (Legendary) stays. A page opens only on openSU's own stage.

Gaps: no plugin is offered for download yet; a plugin added while openSU runs shows at its next start; no pause;
the install folder setting is not passed to a plugin; plugin games are not offered to paired openSUs; Android
refuses program plugins (design, Open). Neither macOS nor Windows was run.

### S029 — CI

`.github/workflows/ci.yml` runs `tools.check ci`: the `packaging/ci` build image on the pinned
Fedora 44 boots systemd, the user manager starts for the runner's uid,
and `tools.check all --in-build-image` runs as that user: Lucent and gpu2d checked out by
commit, configure with Clang (any other compiler is refused), build including the Gamescope fork,
clang-format, clang-tidy, ruff, ctest. A second job builds and smoke-tests the AppImage (S030).
Actions are pinned by SHA, uv by version and checksum, permissions are `contents: read`.
The `android` job builds the signed APK for both ABIs through `tools.package.android build`
(android-port's native prefix cached by its pin) and `release.yml` publishes it. A `windows` job
builds with clang-cl and vcpkg on `windows-2025`, runs the tests on lavapipe and builds and
smoke-tests the installer (S046). A `macos` job builds with Xcode's Clang and vcpkg on
`macos-26` (Homebrew's `llvm@22` only for clang-tidy), runs the tests on the runner's Metal device and builds and smoke-tests the app (S047).
A manual run can pick one platform.

A maintainer's build is the same image: `tools.check` runs deps, configure, build and lint in
`packaging/ci` on the host's Fedora release (`tools/check/container`), and test on the host, so the
host needs podman and none of the build tools or dev packages; a missing one is never installed on
the host, and the CMake refusals name that route and the packages to install by hand
(`opensu_missing_package`). Verified (2026-11-04, Fedora 44 without `pipewire-devel`): a fresh
`build/player` configured and built in the image with Clang, `opensu` run on the host
(`--hidden --render`, `ldd` with nothing missing), an unchanged rebuild compiling nothing, lint
clean, ctest passing twice on the host. `tools.check install` puts the tree in `~/.local` from the
image and the menu entry it installed on the desktop, so the app menu and the desktop run the same
`~/.local/bin/opensu`; the entry's `Exec` is written at install time from the prefix installed to.

Verified: the same steps locally through `tools.check ci`: Clang build including the fork, the
three linters clean, 117 of 119 tests pass and 2 skip (`game_keys`, `pads`: no uinput in the
container). Unverified: a run on GitHub's runners
(rootless podman with systemd as PID 1 there).

### S046 — Windows release

What landed is listed in `docs/issues/cross-platform-releases.md` ("Step 2 as built").

Verified locally (cross-compiled with clang-cl from Linux against xwin, run under Wine 11.20 in a
headless Gamescope, a stand-in OpenSSL): 104 tests configured for Windows, 94 pass; the 7 linking
libcrypto cannot load it here, and `win32_launch` stops at the command-line read Wine lacks. The
Job Object launch (exit code, environment, output file, a grandchild kept in the job, stop) passes.
The Windows tests found three shared defects, fixed (the step's doc lists them).

The installed CI build was run on Windows 11 under KVM (`tools/vm/windows`; the step's doc lists
what was shown): first run, Home, Guide, Settings, Library and a ROM's details draw and take pad
input over the control channel; a generated test ROM played on Mesen from the shell, `Handoff`
saw it start and Close game ended it; the runner's output went to its per-launch log.

Gaps: Steam, legendary and gogdl launches on Windows untested; `PATH` and `OPENSU_ROM_ROOTS` are
split on `:` (wrong on Windows); openSU's own log on Windows needs `LUCENT_LOG_FILE`; no audio
device in the VM, so sound is unshown.

### S047 — macOS release

What landed is listed in `docs/issues/cross-platform-releases.md` ("Step 3 as built"). No Mac
exists here and Apple licenses its SDK only for Macs, so nothing was compiled for Darwin locally;
every check ran on GitHub's `macos-15` runner.

Verified on CI (run 41682803735, 8344b47): Homebrew LLVM 22 build, clang-tidy over the macOS tree,
139 of 139 tests on the runner's Metal device through MoltenVK, the signed `openSU.app` zip
unpacked and verified, its `--render` frame (the first-run integrations dialog, drawn through
Metal) and the bundled runner's frame of the tests' core through the app's MoltenVK. Run
41706050004 (88990d1): the macOS-only `--help`, the app icon in `Info.plist` and `Resources`, and
the log a run with `/dev/null` streams leaves in `~/Library/Logs/openSU`.

Gaps: never run on a Mac: window, pads, audio, Gatekeeper on the ad-hoc signed and unnotarized
app, real launches and their windows, Steam, GOG and Epic Mac installs, buildbot cores and shaders
on a real GPU, the icon in Finder and the Dock.

### S048 — Touch UI

What it does is in `docs/issues/cross-platform-releases.md` (the shell's touch controls) and
gpu2d's `docs/ui-toolkit.md` (the gesture rules). Touch lengths (the 48 dp target, the 8 dp slop,
the 52 dp buttons) are in the display's dp (`fingerDp`), never smaller than the shell's.

Shown on the AVD (`codex_shared_api35`, x86_64) at 1080x1920 (420 dpi) and 1600x1920 (320 dpi)
with real `adb shell input` taps, swipes and key events: the top-bar Menu button opening the Guide
menu and Settings, its Back button and Android's Back closing a page or the menu, the corner
prompts (Select opening a console, Menu the Guide menu, Options a tile's menu, Back), every
hint bar's buttons, a slider dragged, a choice's arrow and a toggle tapped, a list dragged,
a breadcrumb tapped, a long press opening a game's menu, Details from it, a scrim tap closing a
dialog, the folder picker through Android's own, the dock tapped and a hidden dock shown by a
tap, Downloads, and Search typed into through the key grid.

Shown on a Huawei BKY-W09 tablet (2800x1840, 360 dpi, release APK) the same way: the Guide's
Volume label whole, the dock's LB/RB badges gone while touch leads, Settings' Category and the
details page's Change and Scope stepped by a chevron each side, the folder added through Android's
picker, a Paged grid dragged and flung, a long press, a GBA game played with a CRT preset and the
game menu over it, and Search typed into through Android's own keyboard (touch opens it; a pad keeps
the key grid; hiding it ends editing).

Gaps: on the tablet the first Menu tap once did nothing, one chevron tap once stepped twice and one
once went Home, none reproduced. Not run on a real phone.

### S030 — AppImage

`tools.package appimage` builds in an Ubuntu 24.04 container, so glibc 2.39 is the floor (a check refuses
any bundled ELF needing newer), with Clang 22 and wayland, wayland-protocols, libxkbcommon, pixman
and libdrm headers from pinned tarballs for the fork's wlroots. Contents: openSU, its assets, the
sign-in `.xpi`, the fork's `gamescope` in `usr/libexec/opensu/`, the desktop entry and icon, and
the libraries not on every desktop (62, `bundle.HOST_PROVIDED` lists what the host supplies: glibc,
libstdc++, GPU drivers, GL, EGL, Vulkan, libdrm, gbm, X11/xcb, udev, systemd, curl, PipeWire,
ALSA, PulseAudio, GLib, D-Bus). Runtime: the static type 2 one, no libfuse2. `AppRun` is a
symlink to `usr/bin/opensu`, so `SDL_GetBasePath`-relative assets and Gamescope resolve inside
the mount. A `v*` tag runs `release.yml`: build, smoke, GitHub Release with the AppImage, its
`.sha256`, `.zsync` and the `.xpi`; the AppImage is gpg-signed with the
`OPENSU_APPIMAGE_SIGNING_KEY` secret (public key `packaging/appimage/signing-key.asc`).

Verified (`tools.package appimage smoke`, clean Fedora 44 and Ubuntu 24.04 containers with only the
`docs/guide/install.md`'s runtime libraries, no network): the runtime is static type 2 and libfuse2 is absent; it
mounts through FUSE; every bundled ELF resolves; the fork's `gamescope --help` binds every symbol;
`opensu --render` draws the home screen at 1280x800 with assets; the run writes only under the
XDG directories. A signature from a throwaway key is embedded and checks out.

First release: v0.1.0 (2026-10-22, run 39784082662), the published AppImage downloaded, its
`.sha256` checked, and smoked again on Fedora 44 and Ubuntu 24.04 (first-run integrations dialog
drawn).

Gaps: session mode is not installable from the AppImage (the `session` install component is left
out; its entry would name a mount point that changes per run). Fedora's libcurl has no symbol
versions, so the dynamic loader prints "no version information available" for libcurl on every
start there. A Gamescope session itself (nested or own) from the AppImage is unverified, as is a
release run on GitHub.

### S040 — Setting layers and video settings

`settings/setting_layers` keeps every per-game setting at Global, System, Emulator (the core
layer) and Game in `game-settings.json`; a value resolves Game → Emulator → System → Global →
default and names its layer. The `emulator` key lives at the Game and System layers
(`library/emulator_choice`), the romset's match being the game layer's automatic value;
`settings.json`'s old `emulators` and `systemEmulators` move in once at start
(`settings/emulator_pick_migration`). Button mappings use the same `Layer` and keep their whole-map
rule. At launch the shell writes the resolved video settings to a per-launch file and starts
`opensu-retro --settings <file>`; `retro/frame_compositor` places and samples the frame and
`retro/frame_filter` picks the shader for the sampling and the filter (scanlines and LCD grid as
bands on the source pixel grid, CRT ported from crt-lottes). `video.shader` names a `.slangp` in
the pack `library/shader_pack` downloads into `<data>/opensu/shaders/slang/`; the runner builds it
with librashader (`retro/shader_chain`, the pinned `SomeoneIsWorking/librashader` fork built by
`cmake/thirdparty`), which replaces sampling and filter, and refuses the launch when the
library is missing.

Verified, hidden, 2026-10-21 (`scratch/setting-layers/`): `step1/` the presenter split leaves the
runner's frames byte-identical (Kirby frame 600 on mGBA, armwar frame 900 on MAME 2010, before and
after). `runner/`: a frame per choice on Kirby & the Amazing Mirror (mGBA) and Chrono Trigger
(Snes9x, downloaded through Settings › Runners › Emulators in the hidden shell), with validation, picture
boxes in 1280 × 800 matching the rule (SNES 4:3 1067 wide, pixel 914, stretch 1280, integer 3× 896 ×
672, overscale 4× clipped; GBA 1200 × 800 at 5×), sharp-bilinear equal to nearest at GBA's whole 5×
and crisp-edged at SNES's non-integer scale. `shell/` and `launch/`: Super Nintendo set to 4:3 on
its console page and Chrono Trigger to Stretch on its details page ("Set for this game") while
Super Metroid reads "4:3 · From Super Nintendo"; their launches' settings files and the runner
frames from those command lines (stretch, 4:3); a scratch `settings.json`'s game and system picks
moved (log line, files); Kirby's moved pick reading "Set for this game" and Clear game settings
returning it to Automatic; armwar still "MAME 2010 (built-in) · Automatic (romset)" and launched on
`mame2010_libretro.so`.

Filters verified, hidden, 2026-10-21 (`scratch/video-filters/`): `runner/` a frame per filter for
Kirby & the Amazing Mirror (mGBA, frame 600) and Chrono Trigger (Snes9x, frame 1500) in 1280 × 720
at integer scale (pixel aspect, GBA 4×, SNES 3×) and non-integer (core aspect, GBA 4.5×, SNES
3.75 × 3.214), each with validation on and exit 0; `grid-check.txt` divides each scanline and
LCD-grid frame by the unfiltered one and every lit pixel matches 1 − shade × band coverage on the
source grid within 0.011; `crops/*-zoom.png` 8× crops showing the bands on source pixel edges;
the CRT curved with black corners and the shadow mask. Filter None leaves frames pixel-identical
to before the change (`regress/`). `shell/` and `launch/`: Super Nintendo set to Scanlines on its
console page, Chrono Trigger to CRT on its details page ("CRT · Set for this game") while Super
Metroid reads "Scanlines · From Super Nintendo"; their launches' settings files (`crt`,
`scanlines`) and the runner frames from those command lines.

Shader presets verified, hidden, 2026-10-21 (`scratch/shader-presets/`, validation on, 0 errors
in every run): `shell/` the Shader presets row before, during (17 %) and after the 54 MB download,
the Downloads page during (15 %, 8.7 of 54.3 MB) and finished, Check for updates offering the
newer build and the update installing it, Remove; Super Nintendo set to `crt › crt-royale` on its
console page through the picker (nested `bezel › Mega_Bezel` folders shown), Chrono Trigger
overridden to `pixel-art-scaling › sharp-bilinear-simple` from its details page while Super
Metroid reads "crt › crt-royale · From Super Nintendo"; `launch/` their settings files. `runner/`
Super Metroid crt-royale (and overscaled), Chrono Trigger sharp-bilinear-simple, Kirby (mGBA)
with lcd-grid-v2, crt-guest-advanced (LUTs), sharp-bilinear-simple and gba-lcd-grid-v2 (border,
history). A runner without `librashader.so` beside it exits 1 with "shader presets need
librashader, which is not installed (<path>)", which the shell toasts (`shell/21-*`).

Unverified: a visible window under Gamescope; the CRT's and the presets' cost on Deck-class
hardware; the AppImage and CI images with Rust added (not rebuilt); a preset that fails while
drawing (not reproduced; the runner ends with saves written and exit 1, and the shell shows
the ordinary end, not the reason).

The layered settings editor (`app/layered_editor` over `app/layered_settings`,
`docs/design/ui-toolkit.md` step 2): Settings › Game settings' Global row, Settings › Runners › Emulators' console and core rows, the
details page's Game settings button and the quick menu's Game settings row (a panel over the game)
open one editor. Each row shows the value in effect and a chip naming its layer, and opens a sheet with
the value for all games and each override, changed or removed in place, and Add override (again from a
game's settings since 2026-12-29, 627; the frames below show the tabs it had before). Each change is saved at once and sent to the running game
(`POST /video`, `POST /option`). The core's options are schema settings at the core's and the
game's layers, passed at launch as `--option` and remembered per core (`core_option_store`) for
editing while nothing runs. Evidence (`scratch/ui-toolkit/step2/frames/`, hidden shell, Kirby & the
Amazing Mirror on mGBA): three layers in one page (`after-1280-02`), the "Use … from …" list
(`03`), the shader picker (`04`–`06`), Global and console editors (`12`–`14`), the quick menu panel
(`17`), Color Correction changed live (runner reports `GBA`, `19`; colours before and after,
`23`/`24`) and kept after closing and launching again (`22`, the runner's `/options`). Unverified:
touch on the editor, the panel over a game nested in Gamescope. Missing: options a core hides
(`SET_CORE_OPTIONS_DISPLAY`) are still listed; preset parameters, bezels, touch overlays.

A shader preset no longer pays the CPU's part of the frame on top of the GPU's: software cores keep
two frames in flight (`docs/issues/retro-frame-waits-for-the-gpu.md`). On the PC, crt-1tap-bloom
whose GPU time is 16.3 ms went from 56.0/s to 59.7/s; Crash Bandicoot on PCSX ReARMed and
Mupen64Plus-Next (still one frame in flight) ran clean with validation. The tablet holds 59.7/s under the same shader at
2800x1840 (2026-12-25).

### S039 — Opt-in integrations and Steam modes

`settings::Integrations::inForce` turns the saved `integrations` choices into what is in force: a
settings file without them, or with a damaged entry, is everything off, and a fresh start goes
straight to Home with a Set up tile in Library for each integration that is off; Steam's mode is
one the build offers (`steam::clientModes`: Normal, Managed and Isolated on Linux, Normal elsewhere),
without Normal under `--session`; the Steam mode row shows only when more than one is offered. `app::IntegrationSwitch` applies a
change live: the catalog's providers are replaced, the plugins host is made or dropped, standalone
emulator discovery and downloads follow, and Steam is stopped and started in its new mode. Normal
attaches to the desktop Steam (`~/.steam/steam.pid`, a live `steam` process) or starts one on the
desktop outside openSU's scope; the shell then neither holds the pads against it nor closes Big
Picture. Verified by unit tests (`integrations`, `integration_flow`,
`settings_controller`, `client`, `handoff`, `catalog_loader`, `focus_owner`) and a hidden run driven
over the control channel with a scratch home (`scratch/integrations/drive.py`): only ROM shelves and no Steam process with all off, Steam tiles from a fake
root in Normal and Managed with the mode in the log, Epic tiles and `legendary` calls only while
Epic is on, and a fake desktop Steam pid file found and logged (a hidden run attaches to nothing and starts nothing).
Isolated runs openSU's Steam in bwrap (`steam::sandboxArguments`) with the real HOME and login, a
Secret-Service-only session bus (`steam::SecretBus`) and either openSU's four kept virtual pads
(default, on an Xbox id of their own that games outside Steam never see, issue 369) or every input
node. Verified with the player's real Steam in a hidden run
(`--hidden --steam`, `scratch/isolated-steam/tools/isolated_proof.py`): logon with the existing
login in 11.5 s and 14.6 s, the hide atom 0 then 1 at logon, a launch through openSU focused the
game (`shots/proof-{virtual,all}-game.jpg`), Steam's process saw only `event20`–`event23`
(virtual) or the host's input nodes (every controller), and Steam ended with openSU in ~3 s. Gap:
not yet run are Isolated's "Every controller" and kept-pad forwarding with a real pad, game audio
in the sandbox, Isolated in `--session` and NVIDIA nodes; Normal mode has not run against a real
desktop Steam, and its installs need the desktop Steam started with `-cef-enable-debugging`.

### S042 — Platform seams

Each Linux-only concept has one owner whose CMake picks a backend source per `CMAKE_SYSTEM_NAME`;
callers have no `#ifdef`. Linux backends are the previous code moved:

| Owner | Linux | Elsewhere |
| --- | --- | --- |
| `launch::ProcessLauncher` (was `Instance`) | `process_launcher_systemd_scope.cpp` | `process_launcher_unavailable.cpp`: `start` fails with "<program> cannot be started: launching is not available on <OS>" |
| `gamepad::PadSource`, `openPadSource` | `EvdevPads` (was `Pads`): grabs, virtual pads | `SdlPads`: SDL gamepad events, no grab, no virtual pads; `PadOwner`'s claims collapse to Free and Away |
| `app::GameOverlay`, `openGameOverlay` | the window itself, whose keys carry a stage game's shortcuts | Windows, macOS: the raised window (macOS see-through, Windows a `GameBackdrop`); Android: the translucent `ShellActivity` over the runner's |
| `steam::clientModes` | Normal, Managed, Isolated | Normal; the Steam mode row is hidden |
| `config::Locations` on `lucent::platform` | `$XDG_*_HOME/opensu`, `/run/user/<uid>/opensu`, as before | APPDATA/LOCALAPPDATA, Application Support/Caches/TMPDIR as `openSU` |
| `library::coreTarget` | `nightly/linux/x86_64/latest/`, `.so` | `windows/x86_64` `.dll`, `apple/osx/arm64` `.dylib`, `android/latest/<abi>` `_android.so`; any other OS/arch refuses to configure |
| `retro::SharedLibrary` | `SDL_LoadObject` (cores, librashader) | same |
| `device::BatteryReader` | `SDL_GetPowerInfo` | same |
| `app::HostServices::detect` | `host_services_linux.cpp`: logind, SDDM session mode, BlueZ, backlight | `host_services_none.cpp`: all null; no Bluetooth page, no Sleep/Restart/Shut down or session rows |
| `app::DesktopNight`, `openDesktopNight` | `desktop_night_kde.cpp` over `host::DesktopNightLight` | none (null): neutral |
| `fileio::InstanceLock` | `instance_lock_posix.cpp` (`flock`) | `instance_lock_win32.cpp` (an unshared handle) |
| gpu2d `window_platform` | the 32-bit X11 visual for translucency | none |

No part of openSU links X11 itself, and Gamescope is built only on Linux. Verified on this machine against the pre-change tree
(`c49f8b2` built in `build/agent-seams-baseline`) with hidden runs on scratch HOME and XDG dirs
(`scratch/platform-seams/tools/{start,proof,stop}.py`, logs and frames in `runs/{baseline,new-3}`):
a GBA ROM runs in `opensu-<pid>-game-0.scope`, a uinput test pad is grabbed (our `EVIOCGRAB` gets
EBUSY) with one `opensu virtual pad` while it plays, Close game ends the scope and releases the pad;
Settings › Integrations offers Normal, Managed and Isolated; Gambatte downloads from
`nightly/linux/x86_64/latest/` and shows on the Downloads page; Settings and Downloads frames
differ only in the clock pill, Home also in its animated focus ring (`framediff.log`); no battery
icon either way (the only power supply here is a mouse's). `opensu-retro` loads librashader and builds
crt-royale through `SharedLibrary` with a frame identical to the baseline's (`retro-shader/`). The
overlay stand-in in a headless Gamescope (`overlay/`, `gamescope_control` screenshots) gives the
same pixels before and after in interactive, passive and hidden modes. 160 tests pass
(`ctest-2.log`, `game_keys` not run). Non-Linux backends pass `-fsyntax-only` and clang-tidy with
the Linux flags (`non-linux-backends-syntax.log`, `tidy-nonlinux.log`).

`app::ShellSession` is the one owner of the Gamescope session (`src/session` and X11 are Linux's
alone; the neutral types are `src/display`), so a Windows configure (clang-cl, xwin, vcpkg) succeeds.

`src/host` is added on Linux only; the secret store moved to `src/secrets` and the instance lock to
`src/fileio`.

`config` finds openSU's executable through `SDL_GetBasePath`.

RetroArch's and the system's core folders are Linux's backend of `CoreSearch::standard`; elsewhere
only openSU's downloads are searched.

Controller batteries are sysfs on Linux (`controller_batteries_sysfs.cpp`) and none elsewhere.

Windows compile pass: `opensu.exe` and `opensu-retro.exe` compile and link with clang-cl from
Linux (xwin SDK, vcpkg `x64-windows-clangcl`) against a stand-in OpenSSL import library and without
librashader; not run. The POSIX calls behind it went to owners with Windows backends (`src/clock`,
`fileio::writeOwnerOnly`, `fileio::mayUseFolder`, `app::crashName`, `launch::table`), the
remaining fixes are portable C++ (iterators, `clock_cast`, UTF-8 paths, the ELF header read by
offset), and nlohmann/json is found by CMake. Linux: 163 tests pass twice; a hidden run's Home,
Details (clock, "5 days ago") match before.

Gaps: `launch/command.*` has its
`posix_child`/`win32_child` backends and `ownProcessId()` replaced `getpid`; the Win32 backend is
compiled with clang-cl against an xwin SDK and not run. Not run here: a Steam game launch and an AppImage
emulator under nested Gamescope, the real shell's overlay (only `--hidden` runs, which never attach
it), `SdlPads` with a real pad, and the AppImage: `tools.package appimage all` stopped twice in the fork's
submodule clones (GitHub refusing anonymous clones of different repos each time), with 1378 of
1406 build steps done in the Ubuntu container and no openSU compile error.

### S044 — Giveaways

Live run on 2026-10-27 (`scratch/giveaways/proof/`, hidden, 1280x800, no sign-ins, no Steam
client): the stores gave 3 Epic offers (two free now, one upcoming), 1 Steam DLC, 0 GOG; the tile
(`live-library-tile.png`), the list with art (`live-list.png`) and the Steam offer's details
(`live-details.png`); every offer shows, with no content filter (`live-list-nofilter.png`).

Gaps: Claim was not pressed (no real accounts), so the browser and Big Picture paths are unrun; no
GOG giveaway or discounted-to-free GOG game was live, so those parsers ran only on fixtures; Prime Gaming is left out; the new-offer toast was not seen.

### S049 — Game saves and Copy saves

`library::saves::savesOf` is the one owner of a game's saves: each installed emulator of a ROM's
system that keeps saves, with the slots it keeps (account per profile, device, the runner's save
RAM and state, LRPS2's card), each measured, keyed by console and game identity (a Switch title id from the
file's Control NCA, cached as `<size>-<mtime>.id`; the ROM's name for the runner), and where it
would make a slot it lacks (`SaveHome`, with the save sizes from the game's `control.nacp`, cached
as `.saves`). The catalog's `"saves"` says where a standalone emulator keeps them (Eden, Citron,
sudachi: yuzu's NAND, Eden's newer `user/save/account` folders read first; Ryujinx: its `bis`),
the same folders under `~/.var/app/<app id>` for a Flatpak install (`flatpakFolder`);
`retro/save_paths` is where the runner keeps its own. Only an emulator holding a save is a source.
`SaveCopier` copies slot by slot for the kinds the source holds files in, makes a slot the target
lacks as that emulator would (`switch_saves::plannedSlot`, `makeSlot`: yuzu's folder; Kenji-NX's
`<title id>/<user id>` with `ExtraData0`/`1`; Ryubing's next save id with its index entry), backs
up the target's slots and the index it changes under `<state dir>/save-backups/profiles/<profile>/` first, puts them
back if a copy fails, and Undo copy restores the newest backup, removes what the copy made and
removes the backup. The card's reads, copies and undos run on its worker, one at a time, refused
while either emulator runs (`launch::ProcessTree`), with the row showing the bytes written as a
percentage. Sizes read in decimal steps on every screen (`ui::sizeText`).

"Empty" in the first proof (Kingdom Battle's "Ryujinx · Empty") was accurate but misleading:
Ryujinx had the save folder it makes when a game first boots (`ExtraData0`, `ExtraData1`, `.lock`,
empty `0` and `1`) and the game had never written a file, so that undo only put back those 1 KB of
metadata and empty folders, not progress. It now reads "No save yet", and such an emulator is a
target only.

Live runs on 2026-11-04 (`scratch/saves/proof.py`, hidden, one scratch home per run under
`scratch/saves/homes/` with copies of the player's Eden `nand/user/save`, profiles and
`qt-config.ini`, and Ryujinx `bis/user/save`, the save index and `system/Profiles.json`; Eden's
AppImage and keys linked in; a stand-in `ryujinx` script on `PATH`, as Ryujinx is not installed
here; log in `scratch/saves/proof.txt`, frames in `scratch/saves/frames/`):

- Kingdom Battle (010067300059A000): Copy from is Eden alone, Copy to "Ryujinx · No save yet"
  (`a2-kb-card.png`).
- Donkey Kong Country: Tropical Freeze (0100C1F0051B6000), which Ryujinx has no save of: Copy made
  `0100C1F0051B6000/00000000000000010000000000000000` with Eden's `save.bin` in `0` and `1` and an
  `ExtraData0` of program 0100C1F0051B6000, the open profile, type 1, owner 0100C1F0051B6000, size
  0x400000, journal 0x100000 (the NACP's; Kingdom Battle's and Mario Kart's NACP values match the
  `ExtraData0` Ryujinx itself wrote for them); Undo removed the folder, the tree as before
  (`a5`, `a6`, `a7`). Without `save-layout.lock` (Ryubing's layout) the same copy made save
  `0000000000000007` and inserted its entry in program order in both `imkvdb.arc`s,
  `lastPublishedId` 7; Undo put the whole `bis` back byte for byte.
- Mario Kart 8 Deluxe (0100152000022000) with the stand-in Ryujinx running: "Close Ryujinx first:
  it is running", nothing written (`a8-mk8-refused-running.png`); then Ryujinx's save copied over
  Eden's (both real) and undone byte for byte (`a9`, `a10`).
- Kingdom Battle with its scratch Eden save grown to 40,000 files: the row read "Copying saves
  56%" mid-copy (`b-progress-024.png`) while `/state` answered 50 times in the 5.8 s copy; undone
  byte for byte.
- A Flatpak Eden (`~/.var/app/dev.eden_emu.eden`) with Kingdom Battle's save moved to Eden's newer
  `user/save/account/<UUID>/<title id>/0`: refused with "Close Eden first: it is running" while a
  stand-in sandbox ran (`bwrap` with a `/.flatpak-info` naming `dev.eden_emu.eden`, its command
  lines `bwrap ... -- /usr/bin/sleep 600` as a real `flatpak run` tree's are `bwrap --args 75 --
  <command>`, `scratch/saves/flatpak/probe.txt`), then read, copied to Ryujinx and undone
  (`c0`, `c1`).
- `find -newer` over the player's Eden and Ryujinx folders found nothing written.
- Switch keys are read from `keys` beside each catalog NAND of yuzu's line, the Flatpak's after
  the host's (`SwitchInfo::keyDirsOf`): the Flatpak run read them from
  `~/.var/app/dev.eden_emu.eden/data/eden/keys`.

The player's `~/.config/Ryujinx` is in Kenji-NX's layout (`user/save-layout.lock`, saves under
`<title id>/<user id>`), which rebuilds its index from the folders at start; that is why the index
names save ids 1 to 6 with no folders of those names.

Cartridge and disc consoles (`docs/plans/save-transfer.md` step 2): the catalog's `mgba` and
`duckstation` layouts name one save file per game (`mgba_saves`, `ps1_cards`), each slot carries
its `SaveFormat`, and `save_formats` converts through the core's save RAM before anything is backed
up; the runner fits another core's layout of the same cartridge (`retro/save_ram_fit`). Shown in
hidden runs on scratch copies (`scratch/saves3/transfer/run-all.out`, `frames/`): Kirby & the
Amazing Mirror runner to mGBA and undone byte for byte; mGBA's `.sav` with a 16-byte clock to the
runner, which logged `loaded save ... (32768 of the core's 131072 bytes)` and mGBA's `Detected SRAM
savegame` (`g7`); Final Fantasy Adventure's 256-byte MBC2 save loaded as 256 of 256; Crash
Bandicoot's DuckStation card loaded as 131072 of 131072 on SwanStation to its title screen (`p4`).
Two runner defects met on the way are in `docs/issues/runner-core-crashes.md`, both fixed.

Gaps: runner to DuckStation and the gambatte MBC2 fit ran only in unit tests; PCSX2's memory
cards and NVRAM sit in the system folder, outside the profile, and Azahar's and Dolphin's own save
folders under the runner's saves are not read; NDS, PSP and RetroArch's own folders are not read; mGBA's clock is
not carried to the runner, nor gambatte's `.rtc`; a DuckStation title that differs from the
database's save title finds the ROM's card instead; `.yuzu_save_size` (Eden's extended-size note, absent from the player's saves)
is copied as a file like any other.
