---
id: 64
title: Standalone emulators set up for each launch
status: in-progress
created: 2026-11-10
---

# Standalone emulators set up for each launch

Requested 2026-11-10: "we should have this [automatic Cemu pad config] for other non-libretro
emulators like Switch ones or also maybe for all of them", and "Eden ... launches asking for update,
which can't be dismissed without a mouse or keyboard ... we should still be able to update
emulators. We can make our own updater".

## What it does

- Every standalone emulator Painted Wall starts takes input from the virtual pads the game is given, with
  no setup in the emulator: the player's own profile bound to those pads when one exists, a default
  pad profile written when none does.
- No emulator stops on a dialog a pad cannot close at start: its own update check, first-run
  wizard or "new version" prompt is off for Painted Wall's launches.
- Painted Wall's settings stay in the emulator's own files: decided by the player on 2026-11-11 (it may
  change emulator configs permanently, with no need to restore them). Starting the emulator outside
  Painted Wall then runs with them too.
- Updates come from Painted Wall: Settings › Emulators checks and installs each emulator's official
  build (`library/emulator_release`, `app/emulator_downloads`), for every emulator that publishes
  one.

## Order

1. One owner for launch-time config: what `library/cemu_pads` does for Cemu, extended to a
   per-emulator rule, with Cemu its first user. Built: `library/emulator_launch_config` (the rules
   and `writeLaunchSettings`, which writes what they set).
2. Eden and its family (Citron, Sudachi): the Eden update prompt reproduced from boot and turned off for the
   launch; `qt-config.ini`'s `player_N_*` SDL bindings retargeted to the virtual pads' GUID and
   port, and a default profile when the player has none. Built (`library/yuzu_config`): the
   update check off; SDL bindings retargeted to the virtual pad by the GUID Eden keys pads by (the
   name's CRC zeroed, `SDLDriver`'s `GetGUID`) and port N for player N; a Pro Controller for
   player 1, or a connected player, without SDL bindings. Proved with the player's Eden nightly on
   a copy of their config, Kirby Star Allies read-only (`scratch/eden-launch/after2-nightly`):
   before, no press reached the title; after, the pad's presses took it from "Press A" to file
   select, and `qt-config.ini` came back byte-identical. The update prompt the player reported was
   not reproduced: the nightly, v0.2.1 and v0.2.0, with the player's config and with a fresh one
   (`check_for_updates=true`), showed none from boot; upstream builds `ENABLE_UPDATE_CHECKER` off
   by default. A finding, not a fix: the player's Eden has player 1 on the keyboard and their pad
   on player 2, and no virtual pad reached Eden, so any prompt in the game took the keyboard.
   Layout: positional, as Azahar's rule: Switch A is the east button (xpad B), B south, X north,
   Y west, where Nintendo's buttons sit, and where Eden's own mapping of an Xbox pad puts them.
   Handheld: Eden keeps the handheld's bindings in `player_8_` (`NpadIdTypeToIndex(Handheld)`),
   connected instead of player 1 when player 1 is set to Handheld. The rule gives it the first
   virtual pad: its SDL bindings retargeted to port 0, and while it is connected the standard
   layout as a Handheld when it has none, player 1 then left off. Before
   (`scratch/switch-gaps/runs/eden-handheld-before`, the player's config seeded with a Handheld
   player 1 on the keyboard), the rule switched player 1 back to a connected Pro Controller and
   left the handheld on the keyboard, so the presses reached the game through a Pro Controller
   the player had not chosen and both controllers were connected; after (`runs/eden-handheld-after`), the handheld played the
   virtual pad with player 1 off and presses took Kirby Star Allies from "Press A" to file select;
   the seeded copy came back byte-identical (`f70ffe39…`), the real `qt-config.ini` (`0579ff17…`)
   untouched.
   Written in place, kept: before each launch the rule reads the emulator's file as it is now,
   applies its settings and, when that changes the bytes, writes the result through
   `fileio::writeWhole` (a `.part` file beside it renamed over it), so the emulator never reads a
   half-written file. Nothing is put back when the emulator ends. A file the rule makes because the
   player had none (Ryujinx's first-start `Config.json`, Dolphin's `Dolphin.ini`, melonDS's
   `melonDS.toml`) stays. Every key the rule does not set keeps what the player or the emulator last
   wrote, so a setting changed inside the emulator survives; a key the rule sets is set again at the
   next launch. A rule applied to its own output changes nothing, so a second launch writes no file
   (each rule's focused test checks both). A Wii game's remote (step 4) is applied to the emulated
   slots at every launch, since every Wii game shares them.
3. Each other standalone emulator, each with a reproduction of whether a virtual pad reaches the game today
   and what its config binds by (SDL index, name or GUID): Ryujinx, Dolphin, PCSX2, RPCS3,
   DuckStation, PPSSPP, Azahar, melonDS, xemu, Xenia Canary, shadPS4, mGBA. One emulator per change.

   Survey, 2026-11-10, before any per-emulator rule. Runs: Painted Wall `--hidden` in a headless
   Gamescope launching the game for a hidden guest, the emulator on a scratch copy of the player's
   config, eight guest presses (Start, A, A, Down, A, Start, A, B) with a frame before and after
   each, and the input nodes the emulator held (`scratch/pad-survey/`). "Source" is read from
   upstream. In every run the virtual pad was `event20`, SDL GUID `0300cece5e0400008e02000010010000`.

   | Emulator | Binds by | Input today | Start-up prompt | Fix needed |
   |---|---|---|---|---|
   | Ryujinx 1.3.3 | GUID: `Config.json` `input_config[].id` = `<k>-<GUID>`, the SDL GUID as a .NET Guid with the name CRC zeroed, `k` the lowest index free among connected pads of that GUID (`SDL2GamepadDriver.GenerateGamepadId` in 1.3.3, `SDL3GamepadDriver` later) | None, reproduced: Chocobo's Mystery Dungeon kept "Press Any Button" through every press, Ryujinx opened no input node. The player's `Config.json` is version 71 with `GamepadSDL3` and audio `SDL3`, from their own Ryubing master build (2b929c55, no longer installed); 1.3.3 reads up to 70 | `update_checker_type` (`Off`, `PromptAtStartup`, `CheckInBackground`; before version 65 `check_updates_on_start`); the player's is `PromptAtStartup` | Built (`library/ryujinx_config`): each gamepad entry's `id` made `<N-1>-00000003-045e-0000-8e02-000010010000` for the Nth virtual pad, mappings kept; a keyboard player, or player 1 without an entry, a Pro Controller in Ryujinx's default pad layout; `update_checker_type: Off`, `check_updates_on_start: false`; `GamepadSDL3` written `GamepadSDL2`, a version 71 file migrated down to 70 (its audio `SDL3` back to `SDL2`), a newer one left the player's. Proved with 1.3.3 on a copy of the player's config (`scratch/ryu-azahar/runs/ryujinx2`): presses took the title from "Press Any Button" to Select Saved Game and Select Play Mode, no update prompt, `Config.json` sha256 `998773f3…` before and after, the real file untouched. A player without `Config.json` got no pad: Ryujinx's first start writes `LoadDefault`, whose only player is player 1 on the keyboard, and the rule made no file (reproduced, `scratch/switch-gaps/runs/ryujinx-fresh-before`: "Press Any Button" through every press). Ryujinx reads every field of the file (`ConfigurationState.Load` dereferences `gui_columns`, `hotkeys` and the rest), so a file with only an input section would not load: the rule writes 1.3.3's own first-start file at version 70, its keyboard player left out, with player 1 a Pro Controller on the first virtual pad, and removes it after the run. Its `graphics_backend` is `Vulkan`, `LoadDefault`'s choice on any Vulkan host. Proved with 1.3.3 on a copy with `system` and `bis` and no `Config.json` (`runs/ryujinx-fresh-after`): presses took the title to Select Saved Game and Select Play Mode; the file was absent before and after, the real one `998773f3…` untouched |
   | Dolphin 2503a (Fedora) | Name and index: `GCPadNew.ini` `[GCPadN]` and `WiimoteNew.ini` `[WiimoteN]` `Device = SDL/<n>/<SDL name>` or `evdev/<n>/<evdev name>`, `n` the lowest id free among devices of that source and name (`ControllerInterface::AddDevice`). Per game: `GameSettings/<ID>.ini` `[Controls]` `PadProfileN`/`WiimoteProfileN` load `Profiles/GCPad\|Wiimote/<name>.ini` from the config folder, whose `[Profile]` `Device` binds the same way (`InputConfig::LoadConfig`); the player has none | None, reproduced: DKC Returns kept "Press any button on the Wii Remote" through Start, A, A, Down, A until its attract demo; Dolphin held `event20`, but the player's GCPad and Wiimote slots are `XInput2/0/Virtual core pointer` (keyboard and mouse) | Analytics permission (`[Analytics] PermissionAsked`), shown even with `-b` in builds with analytics (upstream Flatpak; Fedora builds it off); the updater is skipped in batch mode; the NKit warning before any NKit disc, even with `-b` (`MainWindow::StartGame`, `NKitWarningDialog`, skipped by `[Interface] SkipNKitWarning`), reproduced: Luigi's Mansion (nkit) never booted | Built (`library/dolphin_config`): `Dolphin.ini` `[Analytics] PermissionAsked` and `[Interface] SkipNKitWarning` true; each `[GCPadN]`, `[WiimoteN]` and per-game `[Profile]` on an `SDL/` device made `SDL/<N-1>/Xbox 360 Controller`, mappings kept; a GameCube slot or profile on anything else (keyboard and mouse, evdev) given a standard GameCube pad there (A south, B west, X east, Y north, Z right shoulder); a Wii Remote not on SDL left as it is (step 4). Per-game profiles are found from every `GameSettings/*.ini` in Dolphin's data folder (catalog `"data"`), a name or a folder of them, the slot naming one first giving its pad. Proved with the player's Dolphin on copies of their config (`scratch/dolphin-launch/runs/`): `dolphin-gc`, Luigi's Mansion with pad 1 on the keyboard, the A presses took it from the intro to file select, New Game and the mansion's first floor; `dolphin-wii`, DKC Returns with an emulated Wii Remote whose per-game profile names another SDL pad, the presses took it from the title through "Controls set to horizontal position" to Select Game and a new game. `GCPadNew.ini`, `Dolphin.ini`, `WiimoteNew.ini`, the profile and `SF8E01.ini` came back byte-identical; only Dolphin's own `TimePlayed.ini` and `btdinf.bak` changed |
   | PCSX2 (player's AppImage) | Index: `inis/PCSX2.ini` `[PadN]` `<button> = SDL-<n>/<input>`, `n` the SDL player index or the first free one (`SDLInputSource::OpenDevice`) | None, reproduced: Crash Twinsanity's attract reel ignored Start and A; the log has "Controller SDL-0 connected" (the virtual pad is SDL-0), but `[Pad1]` is bound to `Keyboard/*` | Setup wizard when `[UI] SetupWizardIncomplete = true` (a fresh config), even with `-batch`; the update check is skipped when a game boots | Built (`library/pcsx2_config`): `[UI] SetupWizardIncomplete = false`, and `SettingsVersion = 1` in a file without it, which PCSX2 would reset to defaults with the wizard on; `[PadN]`'s SDL bindings made `SDL-<N-1>`, inputs kept; a DualShock 2 without SDL bindings (pad 1, or one typed `DualShock2`) given PCSX2's own SDL layout on `SDL-<N-1>`, Analog left off Guide; `inputprofiles/*.ini` bound the same way. Proved on the player's AppImage with a copy of their config (`scratch/launch-rules/runs/pcsx2`): Start and A took Twinsanity from its attract reel through the intro to New Game and the memory card prompt; `PCSX2.ini` came back byte-identical |
   | RPCS3 (player's AppImage) | Name: `input_configs/global/Default.yml` `Player N Input:` `Handler: SDL`, `Device: "<SDL name> <k>"`, `k` counting same-name pads from 1 (`sdl_pad_handler`) | None, reproduced: Time Crisis 4's "(X) OK" autosave notice stayed through every press; RPCS3 opened no input node (player 1 is `Keyboard`, player 2 `Null`) | `GuiConfigs/CurrentSettings.ini` `[main_window] infoBoxEnabledWelcome` (welcome dialog; the player's is false); `[Meta] checkUpdateStart` runs only in the main window, which `--no-gui` skips | Built (`library/rpcs3_config`): every profile under `input_configs/<folder>/` (and `global/Default.yml`, RPCS3's fallback, made when the player has none) binds player N to `Device: Xbox 360 Controller N`: an SDL player keeps its mappings; player 1, or a player on any other handler but `Null` (keyboard, evdev, which enumerates `/dev/input` in directory order, or a DualShock over hidraw), gets `sdl_pad_handler::init_config`'s layout with PS on Guide; `[main_window] infoBoxEnabledWelcome=false`, since the welcome dialog opens even with `--no-gui`. Proved on the player's AppImage with a copy of their config (`scratch/launch-rules/runs/rpcs3`): RPCS3 held the virtual pad, and each A (Cross) closed one of Time Crisis 4's notices, autosave, save data and install, to its Guncon3 screen; `Default.yml`, `CurrentSettings.ini` and `active_input_configurations.yml` came back byte-identical |
   | DuckStation (latest, downloaded) | Index or identifier: `settings.ini` `[PadN]` `<button> = SDL-<device>/<input>`, the device an SDL player index or a persistent identifier (`<GUID>-<serial>`, `SDLInputSource::ResolveDevice`); its data folder is `$XDG_CONFIG_HOME/duckstation` whenever that variable is set, else `~/.local/share/duckstation` (`Core::SetCriticalFolders`) | None, reproduced: the survey's run was blank because the harness sets `XDG_CONFIG_HOME`, so DuckStation read a fresh folder, and from boot it stopped on its launcher-shortcut question (`QtHost::CheckDesktopFile`, asked from an AppImage without `~/.local/share/applications/org.duckstation.DuckStation.desktop`), before any boot or input; that still window never reached openSU's stream (see Xenia Canary). The player's `[Pad1]` is `SDL-0/*`, the virtual pad | The launcher-shortcut question (`[Main] NoDesktopFile`), seen; the update check at every start (`MainWindow::startupUpdateCheck`, `[AutoUpdater] CheckAtStartup`, default true); the setup wizard when `[Main] SetupWizardIncomplete` | Built (`library/duckstation_config`, pads through `library/sdl_pad_ini` as PCSX2's): `[Main] NoDesktopFile = true`, `[Main] SetupWizardIncomplete = false`, `[AutoUpdater] CheckAtStartup = false`; `[PadN]`'s SDL bindings made `SDL-<N-1>`, inputs kept; a digital or analog controller without SDL bindings (pad 1 without a type is analog) given DuckStation's own SDL layout on `SDL-<N-1>`, Analog left off Guide; `inputprofiles/*.ini` bound the same way; the file made for the run when the player has none. Proved with the downloaded build on a copy of the player's data, the host without `XDG_CONFIG_HOME` as the player's session (`scratch/launch-rules3/runs/duckstation`, and `runs/duckstation-xdg` with `XDG_CONFIG_HOME` set, the rule editing `.config/duckstation`): no question, DuckStation held `event20`, Start and A took Crash Bandicoot from its title through the map and loading to N. Sanity Beach, Start paused it; `settings.ini` sha256 `d6863d7c…` before and after, the real file untouched. The folder the rule edits is the one the game reads: games inherit openSU's environment, so the catalog (`"xdgConfig"`) names `$XDG_CONFIG_HOME/duckstation` when the session sets it (`config::Config::sessionXdgConfigHome`), and the Flatpak's sandbox `config/duckstation`, its memory cards with it. Not covered: a changed desktop file's "points to a different location" question, which has no setting |
   | PPSSPP | No device: every SDL pad is `DEVICE_ID_PAD_0` (`SDLJoystick.cpp`), so any pad drives the mapping in `controls.ini` | Source only: no PSP game in the player's folders | None modal: `[General] CheckForNewVersion` adds a dismissable bar on the main menu, which a game passed on the command line skips | None found; confirm with a PSP game |
   | Azahar 2126.2 | GUID and port: `qt-config.ini` `[Controls]` `profiles\N\<button>="engine:sdl,guid:<GUID>,port:<k>,..."`, SDL's full GUID with the name CRC kept, `k` the kth pad of that GUID (`maptype` `guid+port` by default, `SDLButtonFactory`); the active profile is `profile` (0-based) | None, reproduced: OoT3D's "PRESS START" ignored Start and A until its attract demo; Azahar held `event20`, but the player's profile is keyboard only | `[Miscellaneous] check_for_update_on_start` (the player's is true): a dialog when a newer release exists (`OnEmulatorUpdateAvailable`) | Built (`library/azahar_config`): the active profile's SDL bindings retargeted to the virtual pad's GUID and port 0, keys kept; a profile without SDL bindings given the standard layout through SDL's game controller API, positional as Azahar's own xpad automap (3DS A east, B south); `check_for_update_on_start=false`; `nand_directory` and `sdmc_directory` stay the player's. Proved with Azahar 2126.2 on a copy of the player's config (`scratch/ryu-azahar/runs/azahar`): Start took "PRESS START" to file select, the south button (3DS B) back to the title and the east one (3DS A) to file select again; the scratch `qt-config.ini` sha256 `87d32db0…` before and after, the real one `09bdca4b…` untouched |
   | melonDS 1.1 (downloaded) | Index: `melonDS.toml` `[Instance<i>]` `JoystickID` (SDL joystick index, 0 when out of range), raw SDL joystick codes in `[Instance<i>.Joystick]` | None, reproduced: Dawn of Sorrow's intro played through Start and A; the fresh `melonDS.toml` has `JoystickID = 0` and every Joystick bind -1; melonDS held `event20` | None | Built (`library/melonds_config`): `[Instance0] JoystickID = 0`; the player's `[Instance0.Joystick]` codes kept, and when every DS button is -1 the virtual pad's raw SDL codes in the DS's positional layout (A b1, B b0, X b3, Y b2, L b4, R b5, Select b6, Start b7, the D-pad on hat 0 or the left stick); the file made for the run when the player has none. Proved with the downloaded 1.1 (`scratch/launch-rules/runs/melonds`): Start skipped Dawn of Sorrow's intro to its title, A opened the title menu at Game Start, and the next A, DS B, backed out of it; `melonDS.toml` was absent before and after. The player has no melonDS settings; with the file melonDS 1.1 writes on its first start, every button -1, as the before-state (`runs/melonds-seeded`) the same presses did the same and the file came back byte-identical |
   | xemu 0.8.139 (downloaded) | GUID: `xemu.toml` `[input.bindings]` `portN = '<GUID>'` or `'keyboard'`, and with `[input] auto_bind` (default true) a pad that matches no port takes the first port with nothing connected (`xemu-input.c`); the keyboard is bound before any pad; same-GUID pads take any free port listing that GUID | Source only for a game: the player's `xemu.toml` names no MCPX, flash or HDD, so no game boots; it has no bindings, so the virtual pad would auto-bind to port 1, after the keyboard's | `[general] show_welcome` (first-boot window; the player's is false); the update check is Windows-only | Built (`library/xemu_config`): `show_welcome = false` and every port, `port1` to `port4`, given the virtual pads' GUID, so pad N takes port N and the keyboard none; the file made for the run when the player has none. Proved with the downloaded 0.8.139 on a copy of the player's data (`scratch/launch-rules3/runs/xemu`): no welcome window, xemu held `event20`, and on its "Failed to open flash file" error Down focused Ok and A pressed it; `xemu.toml` came back byte-identical, the real file untouched. Not covered: a booted game's input, since the player has no Xbox BIOS |
   | Xenia Canary (player's AppImage) | No config: the SDL driver gives a pad its SDL player index or the first free user slot (`SDLInputDriver::OnControllerDeviceAdded`) | Not reproduced: Marvel Ultimate Alliance never drew; Xenia's log stops after `Setup: Starting audio_system...` and its swapchain (on the GTK window's child, `flip: false`, so through Xwayland), and its window shows only the menu bar. Xenia's log has the virtual pad "Added at index 0" | None found | None expected for binding. The blank stream was openSU's: `stream/host_video`'s `HostVideo::send` dropped every frame while held until the game shows a window and kept none, and Gamescope pushes a PipeWire buffer only when the focused window commits anew (`paint_pipewire`'s commit-id check), so a window still from its first commit (Xenia's menu bar, DuckStation's question) never reached the guest; PCSX2's arrives because it presents every frame. Fixed: the newest frame held back is sent when the hold ends (`scratch/stream-blank/runs/xenia-after`: Xenia's window on the guest from the first look, none in 40 s before). Why the game never draws is Xenia's: its first Dear ImGui frame on the UI thread builds the font atlas with Fedora's `NotoSansCJK-VF.ttc`, which fontconfig returns for the CJK merge and stb_truetype cannot parse, so the atlas is 0x0; the font texture is made 0x0 (validation: `vkCreateImage` extent zero, `vkAllocateMemory` size 0, `vkBindImageMemory` memory `VK_NULL_HANDLE`), RADV faults in `radv_BindImageMemory2`, and Xenia's crash handler then blocks the UI thread in a read, so `RunTitle`, queued to that thread, never runs. Seen with the player's AppImage alone in a headless Gamescope on a copy of its folder, with and without Gamescope's WSI layer (`scratch/xenia-draw/runs/`: the UI thread's stack, the validation log); not Vulkan, the swapchain or a flag (it was made, FIFO, before the fault). Fixed upstream by 583528e8e3 (2026-10-16, a bundled TrueType CJK font, fontconfig fonts proved first); the player's AppImage is from 2026-08-05. Workaround: a Xenia Canary release after that commit (Downloads offers the official build); not run here |
   | shadPS4 (launcher, core `dd18a5f`) | Order: `TryOpenSDLControllers` gives connected pads slots 0-3 in SDL order, each slot only when `users.json` has a user with that `player_index`; shadPS4 makes four default users when the file is absent, and a file's user list replaces them (`UserSettingsImpl::Load`); buttons by name in `input_config/*.ini`; `Input.default_controller_id` is unused | Reproduced for one pad: the player's `users.json` has four users, and the log has "Gamepad registered for slot 0" for the virtual pad, Bloodborne opening it as user 1000. A player who removed users loses those slots | Launcher `qt_ui.ini` `[general_settings]` `checkForUpdates`, `checkCompatibilityAtStartup`, `showChangeLog`: off by default and run only in the launcher's main window (`MainWindow::Init`), which a launch with a game (`-e default -g`) never opens, so none is set | Built (`library/shadps4_config`): `users.json` given shadPS4's own default user (`shadPS4-<N>`, the next free `user_id`) for each slot 1 to 4 without one, the player's users and the rest of the file kept; a file with every slot, without a user list, or that cannot be read stays as it is; no file is made, since shadPS4 then makes its four. Proved with the player's launcher on a copy of their data, `users.json` seeded with one user (`scratch/launch-rules3/runs/shadps4`): openSU gave slots 2-4 users, the file during the launch hashed `07001464…`, byte-identical to the player's four-user file shadPS4 made itself, and the log has "Gamepad registered for slot 0"; the seed came back byte-identical, the real file untouched. Not covered: slots 1-3 (players 2-4) registering, which needs more than the harness's one guest |
   | mGBA 0.10.5 | GUID then order: the player's preferred device (`gba.input.SDLB` `device<i>`, an SDL GUID) else the first unclaimed pad; buttons from `[gba.input.SDLB]` and a profile keyed by the SDL joystick name (`InputController::profileForType`) | Buttons none, reproduced: Kirby's DEMO ran through Start and A until it ended on its own; mGBA held `event20`. Without a profile only the stick and hat are bound (`mSDLInitBindingsGBA`); its built-in profiles match names like "Microsoft X-Box 360 pad", and the virtual pad's SDL name is "Xbox 360 Controller" | None: `updateAutoCheck` is off by default | Built (`library/mgba_config`): `config.ini` `[gba.input-profile.Xbox 360 Controller]` given each key the player's lacks from mGBA's own xpad profile (A on button 1, B on 0, Select 6, Start 7, L 4, R 5), with the d-pad on hat 0 and the left stick on axes 0 and 1. Proved with the downloaded 0.10.5 on a copy of the player's config (`scratch/dolphin-launch/runs/mgba`): Start left Kirby's DEMO for the title, Down moved to the language row and the east button (GBA A) opened the language menu; `config.ini` came back byte-identical, only mGBA's own `qt.ini` changed |

   Renaming the virtual pad (`gamepad/virtual_pad`) to xpad's "Microsoft X-Box 360 pad" was
   considered as one owner-level fix and fixes none of these. SDL2 and SDL3 name 045e:028e
   "Xbox 360 Controller" from their own table before reading the device name
   (`SDL_CreateJoystickName`, `GuessControllerName`), so mGBA's profiles still miss and SDL-name
   keys (Dolphin, RPCS3) do not move. No emulator here auto-binds a recognised pad by name.
   The rename would only change the GUID's name CRC and Dolphin's `evdev/` name. The Cemu rule
   takes that CRC from `gamepad/sdl_guid`, as Azahar and xemu rules would; Eden and Ryujinx zero it. A keyboard-bound player 1 (PCSX2, RPCS3,
   Azahar, Dolphin) needs the per-emulator rule in any case.
4. Wii per-game controls. A Wii game's controls depend on how it holds the remote: sideways
   remote, remote plus Nunchuk, or Classic Controller, with the pointer (IR) and shake or motion.
   A per-game table, keyed by game ID, picks the emulated Wii Remote's extension and orientation.
   It also says where the pointer goes on a pad (the right stick works best) and where shake and
   motion go. A game not listed gets a generic remote plus Nunchuk. The pick is written as a
   Dolphin per-game input profile (`GameSettings/<ID>.ini` `[Controls] WiimoteProfileN` and its
   `Profiles/Wiimote/<name>.ini`), like the other overrides; a
   player's own per-game profile is retargeted (step 3), never replaced. Examples: Donkey Kong
   Country Returns (`SF8E01`; sideways remote or remote plus Nunchuk, roll is a shake, so shake on a
   face or shoulder button) and Super Mario Galaxy (remote plus Nunchuk, pointer on the right stick,
   spin is a shake on a button). Proof game: the player's Donkey Kong Country Returns (USA) (Rev 1).
   Built (`library/wii_controls`, `assets/wii-controls.json`; `library/dump_info` reads the disc's
   game id from its header, plain, RVZ/WIA or WBFS): named layouts (nunchuk, the default; sideways;
   classic) set the extension, `Options/Sideways|Upright Wiimote`, the pointer on the right stick
   (relative, recentred by its click), shake on a button and the rest of the remote's inputs; games
   are keyed by id or its first three characters. For a Wii game with no real remote here the
   Dolphin rule makes Wii Remote slot 1, and any real remote's slot, emulated (`Source = 1`) on the
   virtual pad, since a pad player is not holding a remote; with real remotes here (a DolphinBar in
   Wii Remote mode, a Bluetooth remote) the player's real slots are kept and given back
   (`docs/plans/dolphinbar.md` step 2); each emulated slot gets the game's layout in `WiimoteNew.ini` at
   every launch rather than a generated per-game profile, so a player's own per-game profile, which Dolphin
   reads instead of the slot, still wins and is only retargeted; Bluetooth passthrough is off.
   Listed: DKC Returns (`SF8`, sideways: 2 on south, 1 on west, shake on east or the right
   shoulder, the D-pad on the D-pad and left stick), Super Mario Galaxy (`RMG`, nunchuk) and
   Xenoblade Chronicles (`SX4`, classic), the last two unproven. Proved with the player's Dolphin on
   copies of their config, Wii Remote 1 a real remote (`scratch/dolphin-launch/runs/`, Dolphin's
   input display on in the copy): `wii-table`, presses took DKC Returns from its title to a new
   game, a held shake broke Donkey Kong out of his hut, and the D-pad walked him through 1-1 (pad
   right read as the remote's down, the sideways turn); `wii-nunchuk`, the nunchuk layout for the
   same game, A+B took its Nunchuk-style title, both shakes pounded the hut and the left stick read
   as the Nunchuk's stick, but the run's shakes did not break the hut open, so Donkey Kong walking
   by the stick is not seen. The player's folder holds no other Wii game. Real files byte-identical
   in every run; only Dolphin's `TimePlayed.ini` and `btdinf.bak` changed in the copies.
5. Release sources for every emulator with an official Linux build, so Painted Wall's own Update covers
   them, and an update Painted Wall finds shown on Downloads. Built: Ryujinx (Ryubing's Forgejo,
   `git.ryujinx.app`, no digest), Citron (`citron-neo/CI`'s `nightly-linux` release, the only Linux
   build its site links), Xenia Canary (`xenia-canary/xenia-canary`), and shadPS4 and melonDS,
   whose AppImage ships alone in a zip (`"member"`; shadPS4's is its SDL build, so a downloaded
   AppImage takes the launcher its name matches). The check runs at start and daily while Painted Wall
   downloaded something; each update it finds is a Downloads row with an Update button. No source:
   Dolphin (Linux builds are its Flatpak repositories only), sudachi (no reachable official
   release: its site serves no working HTTPS and its GitHub repositories are gone). Shown with
   Eden: v0.2.0 planted, the start-up check offered v0.2.1 on Downloads and in Settings, Update
   installed it beside the old one and switched, and the next launch ran it
   (`scratch/emu-update/proof/`).

## Libretro versions

Where a libretro core of the same emulator exists (Dolphin, LRPS2, PPSSPP, melonDS DS, SwanStation,
Citra), offering it as a built-in core sidesteps step 3 for that console: the runner owns its input.
That is `docs/issues/more-libretro-cores.md`'s list. No core exists for Switch, Wii U, PS3, PS4 or
Xbox 360; a libretro port of Eden or Cemu is its own project (`docs/ideas.md`), not part of this plan.
