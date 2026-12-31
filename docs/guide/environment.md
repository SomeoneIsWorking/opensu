# Command line, environment and the control channel

## Command line

| Flag | Meaning |
| --- | --- |
| (none) | The shell. From a desktop on Linux it starts its own Gamescope, and Steam and games run inside it ([session.md](session.md)). |
| `--render FILE` | Renders one frame to `FILE` and exits; no window is shown. A maintainer run as `--hidden` is: no Gamescope, no ports, the player's files copied. `--keyboard` draws the keyboard's prompts. |
| `--hidden` | A maintainer run: an unmapped window, no Gamescope, no pads and a free control port, which it logs. A Steam game it starts through fumarole uploads nothing to Steam Cloud. A game it starts is heard by nobody and is shown no real pad; `--sound`, or a sink in its own environment (`PULSE_SINK`, `PIPEWIRE_NODE`), lets it play there. A game the Steam client starts needs one of these. It draws every frame the shown shell would, into an offscreen target its size, so its `[perf] shell loop` lines are what the shown shell costs; like the shown shell it rests five minutes after the desktop and openSU last saw input ([renders-while-screen-off](../issues/renders-while-screen-off.md)). |
| `--stage` | With `--hidden` on Linux, games run on a headless Gamescope of the run's own, as an ordinary run's do, so what openSU does to a game there works: the pads as its mouse, its picture in the shell, its windows. |
| `--steam` | With `--hidden`, starts the Steam client in its mode; end the run with `POST /quit` so Steam shuts down with it. |
| `--sound` | With `--hidden`, plays the UI's and the games' sounds on the default audio device (`PIPEWIRE_NODE` can move them to another sink). |
| `--session` | openSU is the login session, started by the display manager on a top-level Gamescope. |
| `--help` | Lists these. |

Only one openSU runs per user: a second interactive start leaves the first to it.

A hidden run only reads the system volume and never starts the Steam client unless `--steam` asks
(Steam shows as stopped); it never sleeps, restarts, shuts down, scans, pairs, connects or forgets
Bluetooth devices, never turns Wi-Fi on or off or joins, leaves or forgets a network, never writes
the brightness, and starts no GE-Proton check, download or runner
test. The player's settings files are read, and its own changes kept in a folder of its own under
the runtime directory.

`opensu --play ID` plays the library's game ID: in the openSU that runs, whose window comes to the
front, else in the one it starts, once the library lists the game. With `--running` it only asks an
openSU that runs, and exits 1 when none took it. macOS's Add to Applications entries
(`~/Applications/<game>.app`) use both; a hidden run keeps its entries in its own folder. An entry
that starts a game on its own writes the game's output to `~/Library/Logs/openSU/games/<game>.log`.

## Environment

All optional.

| Variable | Meaning |
| --- | --- |
| `OPENSU_STEAM_ROOTS` | Colon-separated Steam install roots. Discovered when unset. |
| `OPENSU_ROM_ROOTS` | Colon-separated ROM roots, each holding one folder per system. Discovered when unset. |
| `OPENSU_EMULATORS` | Per-system command overriding the one found: `ps2=pcsx2-qt -batch {rom};gc=dolphin-emu -b -e {rom}`. |
| `OPENSU_WIDTH`, `OPENSU_HEIGHT` | Window size, default 1280x800: dp for a window on a display (multiplied by the display's scale, kept inside its usable area), pixels for a `--hidden` or `--render` run. |
| `OPENSU_DISPLAY_SCALE` | Pixels per dp of the screen, in place of the display's own scale. Unset, a window on a desktop takes the desktop's scale, and a `--hidden` or `--render` run or openSU's own session takes the recommended scale for the screen (2.5 at 3840x2160, 1 at 1280x800); the desktop's own scale never reaches a hidden run. A phone is `OPENSU_WIDTH=1080 OPENSU_HEIGHT=2400 OPENSU_DISPLAY_SCALE=2.625`. Interface size in the Guide menu multiplies it. |
| `OPENSU_TELEVISION` | `1` takes the screen for a television's where SDL does not: 5% kept clear at the edges and a remote's keys and prompts. For a test run; on Android a debuggable APK reads it from `files/environment`. |
| `OPENSU_NO_VULKAN` | Android, a debuggable APK's `files/environment`: `1` stands for a device without Vulkan, so the page that says so shows. `SDL_GPU_DRIVER=none` there makes the GPU fail to start instead. |
| `OPENSU_ASSETS` | Directory holding the typeface. Defaults to `share/opensu` beside the executable's directory. |
| `OPENSU_HOME_MODE` | `standard` (scrolling grid, default), `pages` (pages with peeks and page dots) `dense` (the scrolling grid with small tiles in as many rows as fit) , `list` (a column of rows beside the focused game's details) or `covers` (the scrolling grid of 2:3 cover tiles). |
| `OPENSU_CONTROL_PORT` | The control channel's port, default 7311. |
| `OPENSU_LAN_PORT` | The port other openSUs reach this one on while LAN is on, default 7312; a hidden run takes a free one ([lan.md](lan.md)). |
| `OPENSU_SESSION` | The name of the session's scopes, default `opensu-<pid>`; a nested session sets it for the openSU inside. |
| `OPENSU_SECRET_STORE` | `file` keeps secrets (the SteamGridDB key, LAN pairings) in an owner-only file under the config dir instead of the desktop keyring. |
| `OPENSU_FILE_REQUESTS` | `session` or `desktop`: a hidden run answers what programs ask for on the session bus given, as openSU does in its own session or on a desktop, for a test run on a bus of its own ([plan](../plans/file-and-folder-requests-from-games.md)). |
| `WINE_FILE_REQUESTS` | Set by openSU for the games it starts, on Linux and Android: the socket openSU's own Wine asks for files and folders at ([the lines](../../src/host/wine_file_requests.hpp)). Without it, or with nobody there, Wine shows its own dialog. |
| `OPENSU_STEAMGRIDDB_API` | SteamGridDB's API root, for pointing a test run at a stand-in. |
| `OPENSU_ACHIEVEMENTS_SERVER` | RetroAchievements' address, for pointing a test run at a stand-in. The shell hands a launch on the built-in runner the account in `OPENSU_ACHIEVEMENTS_USER` and `OPENSU_ACHIEVEMENTS_TOKEN`. |
| `OPENSU_ACHIEVEMENTS_FILE` | Set by the shell for an added native game: where the game may write its own achievements for openSU to show, whole at its start and at each unlock ([format](../plans/achievements.md#a-games-own-phase-7)). |
| `OPENSU_PORT_SOCKET` | Set by the shell for an added game or a plugin's: the socket a fan port with the SDK connects to, to show its options and quick saves ([sdk/port](../../sdk/port/README.md)). |
| `OPENSU_THEMES`, `OPENSU_THEMES_KEY` | The address of the interface themes' repository (`<address>/main/index.json`, its signature with `.sig` after it, the files at `<address>/<commit>/themes/<id>/`), and the public half in hex of the key its index is signed with, openSU's when unset. For test runs. |
| `OPENSU_PLUGINS`, `OPENSU_PLUGINS_KEY` | The same for the plugins' repository, whose files are at `<address>/<commit>/plugins/<id>/<system>/`. For test runs. |
| `OPENSU_EMULATOR_SOURCES` | The address of the emulators' release sources (`assets/emulator_sources.json`, its signature at the same address with `.sig`), for pointing a test run at a stand-in. Only a file signed with openSU's key counts (`tools/emulator_sources.py sign`). |
| `OPENSU_LIBRETRO_THUMBNAILS` | libretro-thumbnails' root, for pointing a test run at a stand-in. |
| `OPENSU_STEAM_STAND_IN` | A root standing in for Steam's store, `/cdn`, `/items` (`GetItems`) and `/assets/`, for a test run. |
| `OPENSU_BATTERY` | The level shown as the system battery, for a test run: `65`, or `65,charging`. The machine's own when unset. |
| `OPENSU_WIFI` | The Wi-Fi shown for a test run where NetworkManager tells none: a signal of `0` to `100`, or `off` for not connected. The machine's own when unset. |
| `OPENSU_CONTROLLERS` | The controllers Settings lists as connected, for a picture of a test run: names split by `;`, in player order, `=65` or `=65,charging` after one for its battery, `own:` before a handheld's own controls, `held:` before one that has A held. The machine's own when unset. |
| `OPENSU_GE_PROTON_RELEASE` | The GE-Proton release to install, as GitHub release JSON, for a test run; the latest when unset. |
| `OPENSU_ROOT_STEP` | A harmless program session mode's install runs through pkexec in place of its installer, for a test run: polkit still asks openSU's agent, nothing is installed. |
| `OPENSU_POLKIT_HELPER` | A program openSU's polkit agent runs in place of `polkit-agent-helper-1`, for a test run: it gets the user as its argument and polkit's cookie on stdin and writes the helper's lines (`PAM_TEXT_INFO`, `PAM_ERROR_MSG`, `PAM_PROMPT_ECHO_OFF`/`ON`, `SUCCESS`, `FAILURE`). It cannot answer polkit, so the action itself is refused. |
| `OPENSU_LEDS` | A folder standing in for `/sys/class/leds` where the stick lights are looked for, for a test run: a `x:rgb:joystick_rings` folder there shows Settings › Devices › Controllers' stick light rows. |
| `OPENSU_SESSION_ROOT` | A folder standing in for `/` where session mode looks for its entry (`usr/local/share/wayland-sessions`, `usr/share/wayland-sessions`) and its selector (`usr/local/libexec/opensu-session-select`), for a test run: an empty folder shows Install session mode whatever this machine has installed. |
| `LEGENDARY_CONFIG_PATH` | Legendary's configuration, as Legendary itself reads it. |

The environment seeds defaults; Settings (from the Guide menu) saves your choices (interface size,
volume, shortcuts, install folders, integrations, ...) in `settings.json` and per-game settings in
`game-settings.json`, both in openSU's config folder, and those win.

## Testing polkit's questions

To bring openSU's polkit agent a BeginAuthentication on any machine, with or without session mode
installed, and change nothing:

```sh
mkdir -p scratch/polkit-test/root
DISABLE_LSFG=1 OPENSU_SESSION_ROOT="$PWD/scratch/polkit-test/root" OPENSU_ROOT_STEP=/bin/true \
    OPENSU_POLKIT_HELPER=<stand-in helper> opensu --hidden
```

Leave `OPENSU_POLKIT_HELPER` out to use the real helper and the system's `polkit-1` PAM stack.
On the control port the run logs, `POST /input` with `guide`, then `down` five times and `a`
(Power), then `down` three times; `GET /state` must show `"screenFocus": "power.installSession"`
before going on, then `a` (the Install question) and `a` (Install). pkexec then runs `/bin/true`
through polkit, which asks openSU's agent, and the card shows. A hidden run refuses Switch to
session mode and Switch to desktop whatever it is pressed ("changes are off in a hidden run"),
and the empty folder means neither is offered.

A stand-in helper takes the user as its argument and polkit's cookie as one line on stdin,
writes one line per PAM message (`PAM_PROMPT_ECHO_OFF <text>`, `PAM_PROMPT_ECHO_ON <text>`,
`PAM_ERROR_MSG <text>`, `PAM_TEXT_INFO <text>`, the text `g_strescape`d), reads each answer as one
line, and ends with `SUCCESS` or `FAILURE`; one that runs `pam_start` on its own PAM service puts
that service in front of the card. It cannot answer polkit, so polkit then refuses `/bin/true`
("This incident has been reported."), which says nothing about the card.

## Control channel

openSU listens on loopback only (port 7311, or the free port a hidden run logs). It is how the
sign-in extension hands over codes and how maintainer tools drive the shell. The machine's other
accounts reach that port too, so every request but `GET /state` needs the
header `X-OpenSU-Token` with the word in `$XDG_RUNTIME_DIR/opensu/control-7311.token`, new at each
start and readable by the player's account alone; without it the answer is 403. The extension hands over
its code without one for 15 minutes after openSU opened the store's page in your browser. A hidden run asks
for none, and neither does openSU on Android.

While Agent access is off in Settings, every request gets 403, `GET /state` and those with the word included, except
what the player's own shortcuts and browser make: `/game/play`, `/game/add` and a store's code openSU waits for.

```sh
curl -H "X-OpenSU-Token: $(cat "$XDG_RUNTIME_DIR/opensu/control-7311.token")" -d Hades http://127.0.0.1:7311/game/launch
```


The probes (`/game/*`, `/details/open`, `/details/settings`, `/search`, `/search/close`, `/settings*`, `/updates/open`, `/themes/open`, `/giveaways/open`, `/library/add`, `/wizard/pick`, `/folder/pick`, `/mods/add`, `/files/request`, `/quick/open`, `/quick/row`, `/guide/pick`, `/keyboard/type`, `/keyboard/settings`, `/mapping/*`, `/browser/*`, `/covers/web`, `/install/*`) do by name what the buttons do,
through the same code. A run that needs to get somewhere or change something uses them, and a
missing probe is added rather than walked to with `/input`. `/input`, `/key`, `/text` and
`/pointer` are for testing input itself.

| Request | Meaning |
| --- | --- |
| `GET /state` | The shell's state as JSON: `section` (the dock tab showing: `home`, `library`, `folder:<id>`), `tabs` (every dock tab so spelt, joined by commas), `interfaceStyle` (`tiles`, `showcase`, `wall` or `split`), focus, open screens, downloads, `settingsOpen`, `folderPickerOpen`, `capturingShortcut`, `volumeShown`, `chordHint`, `mapping`, `mappingFocus`, `mappingTab` (the mapping picker's tab shown), `padCheck` (the check screen's pad: both sticks' x and y and both triggers as games get them, then `|` and the same as the pad reads them), `volumePercent`, `volumeMuted`, `uiScale`, `artworkPending`, `imagesPending`, `libraryLoading` (Home's empty shelf shows the loading spinner), `inGame`, `gameWindows` (on macOS, the windows a Wine game shows inside openSU's, lowest first: `program`, `title`, `kind`, `width`, `height`, and `main`: it fills the screen), `libraryOverGame` (the library covers the running game), LAN's `lanOn`, `lanSeen`, `lanPaired`, `lanCode` (the code a pairing on either side shows) and `lanSaves` (the open details page's Saves fact), `profile` (the profile played as) and `profiles` (how many) and more. `elsewhere` lists the installs asked of paired devices (`device`, `game` as that device's id for it, `title`, `state`: `asked`, `queued`, `downloading`, `paused`, `installing`, `licence`, `finished`, `failed`, `cancelled`; `percent` or null, `note`: the device's own line or why it failed, `away`: it can't be reached now), and `installers` the paired devices in reach that take installs (`device`, `games`: how many they could install, null until listed); `suspended`, the ids of the games suspended here, which `launching`, `inGame` and `gameIds` leave out. |
| `POST /input` | A button name: `up down left right a b x y l1 r1 l2 r2 l3 r3 select start guide search`. `guide+a` holds buttons together; `guide 1500ms` holds them that long, up to 10000ms. `keyboard` or `remote` after it says what pressed it, for the prompts; `start remote` is a TV remote's Menu key, or OK held. |
| `POST /key` | A key combination, such as `ctrl+up`, posted to the window's event queue as a real keyboard's. |
| `POST /text` | Text typed as a real keyboard's, so Enter in a field being edited submits it. |
| `POST /pointer` | A mouse or finger event in window pixels: `move X Y`, `click X Y`, `tap X Y` (a finger), `finger-down X Y`, `finger-move X Y` and `finger-up X Y` (one finger held across them, for a swipe), `down X Y BUTTON`, `up X Y BUTTON` (`left`, `middle`, `right`), `wheel X Y NOTCHES [SIDEWAYS]`, or `nudge DX DY`: motion in the mouse's counts with the pointer staying put, as a held pointer (remote play's lock) reports it. Each is posted to the window's event queue. |
| `GET /frame.png` | The next frame, as PNG. |
| `POST /record`, `POST /record/stop` | `FPS PATH`: every frame from now on written raw (RGBA, the size the answer gives) to PATH at FPS a second, paced by the clock, the last repeated for a tick with none; for a named pipe an encoder reads. Stop closes it and says how many frames were written and repeated. `opensu-retro`'s channel takes the same two. |
| `GET /frame.rgba` | The next frame as raw RGBA, its size in the `X-OpenSU-Width` and `X-OpenSU-Height` headers; for recordings, which grab frames faster than PNG compresses them. |
| `POST /game/play` | A game id: plays it once the library lists it and raises the window, as `--play` does; the answer comes before the launch. |
| `POST /game/add` | The path of a game's program or shortcut, a ROM, or a folder holding either: adds it as `--add` and the file manager's Add to openSU do, the game's card asking its title first, and raises the window. |
| `POST /game/launch` | A game id (`steam:504230`): launches it as its details page's Play does, beside any games already running here; a paired openSU's copy (`lan:<host>:<id>`) plays from that host. 404 for an unknown id, 409 while that game runs or when the launch is refused (`/state`'s `toast` says why). `/state`'s `gameId` is the game in front, `gameIds` every game launched or running here. |
| `POST /game/close` | Ends the game in front, or remote play, as Guide › Close game does, without its question; with a game's id as the body, that game, as Now playing's Close does, or its wait to start (an emulator download). 409 when none runs, 404 for a game that neither runs nor waits. |
| `POST /game/front` | A running game's id: puts it in front, as Now playing's Resume does. 404 for a game that does not run. |
| `POST /game/suspend` | A running game's id: suspends it, as Guide › Suspend game does; `/game/front` or its page's Resume has it go on. 409 when it does not run or cannot be suspended. |
| `POST /game/setting` | `game > key > value`: sets one setting at the game's own level as its Game settings page does (`default` clears it there); 404 for a game or a key its settings do not offer. `launchOptions` takes what the game's Launch options box takes. |
| `POST /details/open` | A game id: opens its details page, searching for its title when it is not on the shelf shown. |
| `POST /details/settings` | A game id: opens its details page, then its Game settings page, as that row does. ` > ` and a setting's key after it (`Super Metroid > shader`) opens that setting as its row does. |
| `POST /details/row` | A game and one or more rows of its details page, ` > ` between them (`Super Metroid > saves`): opens the details page and picks each row, as A does. 404 when the page has no such row. |
| `POST /search` | Text: opens the search card with it typed; the answer says how many results. |
| `POST /search/close` | Closes the search card, as Back on it does; 409 when it is not open. |
| `POST /install/on` | `device > game` (`Fedora > I Am Fish`), each by id or name: asks that paired device to install the game, as Install on it does, without its question. 404 when no such device in reach lets this one install there, or it lists no such game to install. `/state`'s `elsewhere` tells how it goes. |
| `POST /install/cancel` | `device > game`: calls that install off, as Cancel in Downloads does. 404 when none is under way. |
| `POST /install/games` | A paired device by id or name: opens its Install games page, over Settings › Devices › Paired devices. 404 when none such in reach lets this one install there. |
| `POST /settings/open` | `Category` or `Category/Row`, each by id or label (`Display/Interface size`): reads what Settings shows, as opening it does, and opens Settings there. A page in a group (`LAN`, in Network) is named by itself; a name a page had (`Controls`, `Saves`) opens it too. A 404 lists the pages, or the category's rows. |
| `POST /themes/open` | Empty, or a theme's id (`skyline`): opens Settings › Appearance › Get more themes, or that theme's page over it, whose buttons are `theme/main` (Get, Update, Use or Cancel), `theme/use` and `theme/remove` for `/screen/pick`. Answers how many `themes` are listed and `updates` wait, and the list's `status`. A 404 lists the ids, none until the list was read. |
| `POST /updates/open` | `Tab` or `Tab/Row`, each by id or label (`openSU/Update`, `Flatpaks/Update all`): opens Settings › System › About › Updates, the Downloads screen's Updates tab, on that kind and, with a row, acts on it as A does. A 404 lists the kinds, or the kind's rows. |
| `POST /library/configure` | A store's key (`steam`, `epic`, `gog`): Configure on its Library tile, as Start's menu does there. |
| `POST /library/add` | A row of Library's Add page by id (`set-up:steam`, `add-game`): opens the page and picks it, as the Add tile does. A 404 lists the rows. The answer names the screen on top (`wizard/steam-login` for Steam through fumarole). |
| `POST /wizard/pick` | A row id on the integration wizard's page on top (`wizard.kind.fumarole`, `wizard.login.page`, `wizard.login.heroic`, `wizard.login.copy:<peer id>`): picks it as A on it does. 409 when no wizard page is on top. |
| `POST /quick/open` | Empty, a tab's number from 1, `game` (the Game tab, wherever it is), or `customize`: opens Quick settings on that tab, or on the first tab in Customize, closing the Guide; open already, it opens again there. 404 for a tab it does not have. |
| `POST /quick/row` | A row id and a step (`system.powerProfile 1`): steps that row of the open Quick settings, as Right (or Left, for a negative step) on it does. A 409 when Quick settings is not open. |
| `POST /guide/pick` | A Guide menu row by id or label (`Game settings`, `Close game`), Players' and Windows' rows included (`Continue here`, `guide.kick/<peer id>`, a window of the game by its title or `guide.window/<id>`): opens the menu and picks it, as A on it does, without a row's question. A 404 lists the rows. |
| `POST /mapping/open` | `global`, `guide chords`, `emulator:<id>` (`emulator:pcsx2`) or a game by id or title: opens the mapping card on it, as its row in Settings › Devices › Buttons and shortcuts or the game's Controls row does. A 404 for an unknown one. |
| `POST /mapping/pick` | An item of the open mapping card by id (`button.r5`, `gyro`, `mousePreset`, `clear.game`; on the Global chords card `chord.start.l2`, `add`, `hold`; a button opens its bindings panel), or a row of the focused button's panel by its level's kind and what it sets (`game:button.up`, `global:chord.start.up`, `game:withChord` for Chord, `game:stick.left` with L3 focused and `game:stick.right` with R3; the kinds are `global`, `system`, `emulator`, `game`; ` > remove` or ` > off` after a row does what its × or Off does), then optionally ` > ` and a picker tab (`global:button.r5 > Keyboard keys`), then optionally ` > ` and a tile on it by its label (`global:button.r4 > Mouse > Gyro as mouse while held`, `gyro > Gyro mouse speed > 150%`, `game:stick.left > What the stick does > Mouse, 100%`): A on the item (its picker, or Add chord's listening), then that tab, then A on that tile. The answer has `mapping`, `tab` and `focus`, or with a tile `chosen`, the focused `item` (the panel row when the pick came from one) and its `value`. A 409 when the card is closed; a 404 lists its items, the picker's tabs, or the tab's tiles. |
| `POST /keyboard/type` | Text typed on the open on-screen keyboard, as its keys type it: into the field it edits, or into the game in front when it is open over one (`/guide/pick Keyboard`). A 409 when it is not open. |
| `POST /keyboard/settings` | A part of the open on-screen keyboard's settings, pressed as a tap on it: `toggle` opens or closes them, `smaller`, `larger`, `daisy`, `regular`, `english` and `turkish` change it while they are open. Answers `open`, the `size` shown in percent, the `style` (`daisy`, `regular`) and the `language` (`en`, `tr`). A 409 when the keyboard, or for a change its settings, is not open. |
| `POST /browser/open` | An address, or words to search: opens it in openSU's browser on the stage, in front of the game while one runs (`app::WebBrowser`). A 409 says why it cannot. |
| `POST /covers/web` | On an open Choose artwork, Search the web: its image search, or the address in the body, opened in the browser picking a picture as the button does. A 409 when the picker is not open or there is no browser. |
| `POST /browser/close` | Closes the browser; the game is in front again. A 409 when it is not open. |
| `POST /look/answer` | `download` or `not now`: answers the question about what a visual preset needs downloaded, as its buttons do. `/state`'s `lookQuestion` is its text while it is up; 409 when it is not. |
| `POST /screen/pick` | A widget id on the toolkit screen on top (`/state`'s `screenFocus` names them, `section/Resolution and upscaling`, `row/scaling.resolution`): focuses it and presses it, as A does. 404 when the screen has no such widget. The Workshop page's are `workshop/tabs/subscribed`, `workshop/tabs/browse`, `workshop/sort`, `workshop/tag`, `workshop/find`, `workshop/item/<id>`, `workshop/previous`, `workshop/next` and `workshop/retry`; an item's page has `workshop/change` (Subscribe or Unsubscribe) and `workshop/related/<id>`. `POST /details/row` `Game > workshop` opens the page. The Friends screen's are `friends/showing`, `friends/retry` and `friend/<id>`; a friend's page has `friend/join`, `friend/game` and `friend/message`. |
| `POST /giveaways/open` | Opens the Giveaways screen, whose offers are `offer/<store>:<id>` for `/screen/pick`, and an offer's button `claim`. |
| `POST /friends/open` | Opens the Friends screen, or with a Steam id in the body that friend's page; answers how many `friends` are listed. The screen makes one Steam sign-in. |
| `GET /settings`, `POST /settings` | The settings as `settings.json` holds them; a POST takes a JSON object of keys (`{"uiScale": 140}`, null for the default), saves and applies it as the Settings screen does, and answers with the result. A key or value the file would refuse is a 400 and nothing changes. |
| `GET /folders`, `POST /folders` | The player's folders (`id`, `name`, `icon`, `parent`, `path`, `rule` that fills it, `games` put in by hand and `removed` from what fills it, by the key a game's choices are kept under, and `tabs`, the folders shown as tabs); a POST takes one change as the folder pages make it: `{"op": "create", "name", "parent", "rule"}` (the answer has the new `id`), `fill` (`id`, `rule`), `rename` (`id`, `name`), `icon` (`id`, `icon`), `parent` (`id`, `parent`, empty for the top), `delete` (`id`), `pin` or `unpin` (`id`: shown as a tab or not), `add` or `take` (`id`, `game` by id or title). A `rule` is the filters joined by commas, in this order: `installed`, `elsewhere` or `not-installed`; `favourite`; `tag:<id>`; `source:<folder key>`; the setting `filter` is spelt the same way. A 409 when it changes nothing. |
| `POST /tab` | A dock tab as `/state`'s `section` spells it (`home`, `library`, `folder:<id>`): shows it, as a Guide place does. |
| `POST /idle` | `{"dim": s, "sleep": s}`, either left out: the idle delays of openSU's own session (`host::IdleSleep`: dim after `dim` s without input, sleep `sleep` s later) until it quits; answers the delays in force. Refused (409) outside openSU's session. |
| `POST /screen/off`, `/screen/on` | Turns the screen and the stick lights off as the Guide menu's Power › Screen off does, and on again (`app::ScreenOff`); `/state`'s `screenOff` says which. The player's next touch turns them on; `/input` and the other injected input do not. How long an untouched screen stays on is the setting `screenOffAfter`, in minutes, 0 for never. Refused (409) outside openSU's session and in a hidden run. |
| `POST /folder/open` | A folder's id: shows it open in Library, inside the folders above it, as Go to folder does. |
| `POST /folder/pick` | A row id on the folder page on top (`folder-pick:<id>` on Add to folder; `installedOnly`, `source`, `filterTag`, `filterFavourites` and `folder-fill` on an automatic folder's), and a step after it for a row with a list (`filterTag 3`): picks it as A on it does. 409 when no folder page is on top. |
| `POST /mods/add` | On an open Mods page, a file's whole path: looks at it as Add from a file does once it is picked, and asks whether to install what is in it. 409 when no Mods page is open. |
| `GET /files/request`, `POST /files/request` | What a program asks the player for, on the file chooser: `shown`, `askedThere` (the player who plays the game from another openSU is asked instead), `waiting` (how many are behind it), `title`, `note` (who asks), `several`, `folder`, its `folders` and `files`, `ticked`, `name`, `filters`, `filter`, `places`, `refusal`. A POST does one step as the card does and answers the same: `{"op": "enter", "path"}`, `pick` or `tick` (`path`), `name` (`name`), `filter` (`name`), `take`, `cancel`. On an openSU that streams a game it is what that game asks on its host, `stepping` while the host has not answered the last step. Refused (409) where openSU does not answer programs, and for a step while none asks. |
| `POST /menu/pick` | A tile on the shelf showing (a game by id or title, or a store, console or folder by its key (`launcher:steam`) or name), ` > `, and an entry of its menu by id or label (`Hades > Add to folder…`): opens the tile's menu on it and picks the entry, as A on it does. The answer has `picked` and the screen on `top`; a 404 lists the menu's entries. |
| `POST /quit` | Closes the shell. |
| `POST /signin/gog/start`, `/signin/epic/start` | Opens the store's sign-in page, as its Library tile does: the answer's `browser` is true when it opened in openSU's browser, which finishes the sign-in. A 409 says why it cannot ([stores.md](stores.md#signing-in-to-gog-and-epic)). |

`opensu-retro` has a channel of its own for each launch, on a free loopback port it announces in
the file `OPENSU_RETRO_CONTROL` names: `/status`, `/state/save`, `/state/load`, `/reset`, `/video`,
`/option`, `/options`, `/input`, and `/frame.png`, `/frame.rgba` and `/record` in hidden runs. The shell's quick menu uses it.

`uv run --frozen python -m tools.screenshots` drives hidden runs through both channels to make the
README's screenshots (`--profile real` on your own library, the default `demo` on a freely
licensed one, offline).
`uv run --frozen --group sounds python -m tools.trailer` records hidden runs on your own library
as video, each take written by openSU itself through `/record`, and cuts them, with title cards,
captions and music it synthesizes, into `scratch/trailer/opensu-trailer.mp4`; `--only NAME,...`
records just those shots again. `--guest HOST` adds remote play: openSU in a headless Gamescope
streams a game to the openSU guest on that ssh host, which records its own screen.
