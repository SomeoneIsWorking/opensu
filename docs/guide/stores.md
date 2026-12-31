# Stores, Steam and your own games

openSU ships no games and does no store's work itself where the store has a client: Steam and
Legendary keep doing their own authentication, downloading and cloud sync, and openSU reads what
they have installed and hands launches back to them. GOG is signed in by openSU itself, and `gogdl`
downloads its games.

## Integrations

Only the ROM library and the built-in libretro runner are on by default. Steam, Epic, GOG,
standalone emulators, plugins and LAN ([lan.md](lan.md)) are each added from Library's Add
tile, which runs that integration's wizard (Steam: fumarole or the client, the client's mode, then
the sign-in); one not added starts nothing, reads nothing and shows nothing (no client, no
`legendary`, no tiles, no Settings pages). A fresh start goes straight to Home with all of them
off. An added one's tile menu (Start) configures it, removes it or puts it on Home; integrations
with no tile (standalone emulators, plugins, LAN) have Remove at the top of their Settings page.
On Android standalone emulators, plugins and LAN are offered, and Steam through
[fumarole](#windows-games-on-android) on a 64-bit ARM device with Android 12 or newer.

## Steam modes

| Mode | Where | What openSU does with Steam |
| --- | --- | --- |
| Off | everywhere | Nothing; no Steam games listed. |
| Normal | Linux, Windows, macOS | Uses your own desktop Steam: attaches to the one running, or starts it on the desktop and leaves it running, and launches through it (`steam -applaunch`, `steam://` elsewhere). It never holds the pad against Steam or closes its windows. |
| Managed | Linux | Runs openSU's own Steam in the background inside openSU's Gamescope with `-cef-enable-debugging`, which opens Steam's DevTools on 127.0.0.1:8080; that is how it reads download progress and starts installs through Steam's own installer. openSU holds the pad so Steam never sees Guide, closes Big Picture, and ends Steam on exit. |
| Isolated | Linux | Managed, with Steam in a bubblewrap sandbox that sees your real home and login but only openSU's four virtual pads (or, by choice, every controller), and a session bus that offers only the Secret Service. |

openSU starts Steam with `steam` on PATH, or, when the distribution's package is gone, with the
`steam.sh` Steam keeps in its own install (`~/.local/share/Steam`, `~/.steam/steam`).

Under `--session` (openSU as the login session) only Managed and Isolated are offered. A desktop
Steam serves its DevTools only when started with `-cef-enable-debugging`, so Normal mode's installs
and download progress need that flag. Steam's Big Picture does not open inside openSU's session:
Guide in the shell never reaches Steam, and Big Picture opened any other way is closed and the
shell put back in front.

Steam's settings open only from its Library tile: Start on the Steam tile, then Configure. The page
holds what Steam's games come through (fumarole or the Steam client; a pick asks as adding Steam
does, and a switch keeps the games installed), the client's mode, its libraries with free space and games (add one, set the default, remove an
empty one; read-only while Steam is not running) and the folder Steam installs into. Configure on
the Epic or GOG tile opens that store's own page, its install folder, which follows openSU's
default install folder until you pick one. Settings › Library › Install folders shows the folder each store
installs into and whether it is the store's own, the default or an override.

## Signing in to GOG and Epic

Sign-in happens on the store's own page. Where openSU runs on its Gamescope stage, the page opens in
openSU's own browser: the controller is its mouse, Start closes it, and the sign-in finishes by
itself when the store's page ends on its code. It keeps its cookies in openSU's data folder.

Elsewhere the page opens in your own browser with `xdg-open` (`open` on macOS), and a small browser
extension hands the code the page ends on to openSU's control
channel and closes the tab. openSU takes the code for 15 minutes after it opened the page, so start the
sign-in there. The build packs it as `~/.local/share/opensu/opensu-signin.xpi` (for
the `$HOME/.local` prefix); a release carries it beside the AppImage.

Zen does not require signed extensions, so it can be installed for good: close Zen, copy the `.xpi`
to `<profile>/extensions/opensu-signin@opensu.xpi` (the Flatpak's profiles are under
`~/.var/app/app.zen_browser.zen/.zen/`), and add to the profile's `user.js`:

```js
user_pref("xpinstall.signatures.required", false);
user_pref("extensions.autoDisableScopes", 14);  // enable add-ons placed in this profile
```

Firefox release builds enforce signing, so there it can only be loaded per session:
`about:debugging` › This Firefox › Load Temporary Add-on › the `.xpi` (Ctrl+L takes a typed path).
A Flatpak browser cannot load the bare `manifest.json`: its file picker hands over only the chosen
file, not the scripts beside it. The extension talks to port 7311, openSU's default
`OPENSU_CONTROL_PORT`.

```sh
curl -X POST http://127.0.0.1:7311/signin/gog/start   # opens GOG's sign-in page
curl -X POST http://127.0.0.1:7311/signin/epic/start  # opens Epic's, through Legendary's login
```

`POST /signin/gog` and `POST /signin/epic` take the authorization code as the body; the extension
does that for you. Epic's code is given to `legendary auth --code`. GOG's token is kept in
`$XDG_DATA_HOME/opensu/gog-token.json` (default `~/.local/share/opensu`), readable by you only.

Adding Epic or GOG (Library › Add) offers the sign-ins there are to copy before the store's page:
**Copy from Heroic** when Heroic on this PC (its package or its Flatpak) is signed in to the store,
and **Copy from <name>** for another openSU paired with this one, which that openSU's player allows
first ([lan.md](lan.md#copying-a-stores-sign-in)). An Epic session Legendary already keeps here is
used as it is, with nothing to pick. Epic grants the copy a session of its own; a copied GOG sign-in
is the same one on both sides, so signing out on GOG's site ends both.

## Installing GOG games

openSU downloads a game's Windows build itself: Install goes on after a stop, an update fetches only the
parts that changed, and either mends files that are damaged. A Linux build, and starting a GOG game, go
through `gogdl`, Heroic's standalone GOG downloader (no Heroic launcher). Install it once, without root, pinned to the revision openSU was written against:

```sh
uv tool install "git+https://github.com/Heroic-Games-Launcher/heroic-gogdl@ac1580aeb004dda75557c97be9cc3105d50eeecb"
```

It needs a C compiler, for its xdelta3 extension. On Linux and macOS a game with a build for that
system is downloaded as that build; otherwise the Windows build is downloaded and run under Wine
([wine.md](wine.md)). A game with both has an Install and a Play for each on its page, "macOS" (or
"Linux") and "Windows", and both can be installed at once. **Make default** under More on its
page says which one its tile plays or installs. Updating or uninstalling one leaves the other; play time, settings and
favourites are the game's. Games land in `$XDG_DATA_HOME/opensu/gog-games/<id>/`, the Windows build of a game with
both in `<id>-windows/`.

## Steam games without Steam

On a machine with no Steam client and [fumarole](https://github.com/SomeoneIsWorking/fumarole) on
`PATH`, signed in (`fumarole auth`), every Steam game you own that has a Windows build is listed,
not installed; on macOS, so is one with a macOS build. Install downloads it with `fumarole install`,
into the folder Settings › Library › Install folders names for Steam (a Steam library is shared with the Steam
client, any other folder keeps the games), else Steam's own library, else fumarole's own data folder.
Play starts it with `fumarole launch`: a Windows build under
Wine ([wine.md](wine.md)), a macOS build as it is. On macOS a game with both has the two Installs and
Plays described for GOG above, and the Windows build of a game the Steam app installed can stand beside it. The owned list is read once per start of openSU.
Steam turned on in settings from before the Steam kind existed, on a machine with no Steam client
where fumarole is in use, starts as Fumarole and saves that kind.

With Steam added through fumarole, the games the Steam client installed are listed installed too,
beside the owned games fumarole can install. One whose Windows build Steam installed (it runs under
Proton) plays through fumarole: fumarole finds the install in Steam's libraries and runs it as it
runs its own, so the Steam client need not be running. A native Linux install, which fumarole
cannot run, still starts through Steam. The same holds while openSU does not start Steam.

A game both the Steam client and fumarole have installed, in one shared folder or each in its own, plays through Steam.
**Runs through** on its page's settings picks fumarole's copy for that game, with its updates, Workshop and
uninstall. Each copy has saves of its own.

Adding Steam through fumarole (Library › Add › Steam) signs it in: a QR code for the Steam mobile
app, this PC's Steam login, or **Copy from <name>**, the sign-in of another openSU paired with this
one on your network, which that openSU's player allows first ([lan.md](lan.md#copying-a-stores-sign-in)).
A fumarole that already keeps an account skips that step: Steam is added at once, signed in as
that account. A setup from before fumarole was a way to get Steam, with Steam off, gets Steam
through fumarole on its first start when fumarole has installs or an account, so its games stay
listed.

After many sign-ins in a short time Steam refuses the account's next ones for a while. openSU then says
"Steam is refusing sign-ins for now. Try again later.", keeps the games listed and asks again after half an
hour, or when you refresh the library. The sign-in is still good: signing in again does not help. When the
sign-in has run out, or Steam has refused it for a day, openSU says so, and Library › Add has **Sign in to Steam**.

openSU needs a fumarole that has `fumarole library`. With an older one it names that program and says it is older than
this openSU, and shows the games installed and the last list of the others until fumarole is updated.

## Windows games on Android

The APK from GitHub installs and plays a Steam account's Windows games on the device itself, on a 64-bit ARM device
with Android 12 or newer. Add Steam from Library's Add tile, or press **Install here** on the page of a paired
computer's Steam game; sign in with the QR code, and press Install on a game's page. The first game also needs Wine, which openSU downloads (about 270 MB, a gigabyte unpacked; Settings › Runners › Wine); it
comes with FEX, which runs the games' x86 code, and DXVK. Back opens the Guide menu over a running game. A touch is the
mouse, and controllers work. Games with anti-cheat do not start, and GOG and Epic are not on
Android. Google Play's openSU has none of this, as Play lets no app fetch a program.

## Steam Workshop

A Steam game that comes through fumarole and has a Workshop has a Workshop row on its details page. The page has two
tabs:

- Subscribed: the items the account is subscribed to, with what each one is doing (downloading, waiting, up to date).
- Browse: the game's Workshop, thirty items a page, sorted as picked, by one tag if wanted, and searched by words typed
  on the on-screen keyboard.

An item opens with its pictures, its text, size, author's tags and what it needs, and Subscribe or Unsubscribe.
Subscribing downloads the item; Downloads shows it and can cancel it, also after the page is closed.

Subscribed items are kept up to date in the background, as Steam does: once a day, and after the game was played.
Nothing is checked when a game starts. Only a game whose items are coming down just then waits for them, with the
progress on the launch card. If they fail, the game starts with the items it has. Cancel on the card stops the start.

## Mods of fan ports

A fan port that tells openSU how it takes mods has a Mods row on its details page and in the Guide. The page shows the
mods that are there. Add a mod installs one from a file: a `.zip`, or a type the game names. The question before it
says how large the mod is and whether it contains program code. A mod file opened with openSU installs as well.

Browse lists the game's mods at Thunderstore or GameBanana, where the game names its page there; no account is needed.
Install on a mod's page downloads and installs it, and says Update when the site has another file than the one here.

A mod's page turns it on or off and sets its place in the loading order, where the game takes that from openSU. Remove
takes away a mod installed by openSU; one put there by hand stays.

## Which way a game starts

Some games start in several ways, such as with or without mods. Play asks which first. With "Always use this option"
on Yes, the way picked is kept and Play stops asking. Starts by, on the game's settings, shows it and changes it back
to Ask when starting. When the store changes that way, Play asks again.

The row costs no Steam sign-in. The page signs in once when it opens. When Steam refuses for signing in too often, the
page says so and has a Try again row; nothing is retried by itself.

With the Steam client as the source of games, the client keeps the items and the row is not shown.

## Friends

Library's Friends tile lists the account's Steam friends: those playing, with the game and what they do in it, those
online, and the rest with when they were last seen. The list changes by itself while it is open. The tile shows when
Steam comes through fumarole and an account is signed in; with the Steam client as the source of games, the client's
own friends list does this.

- A friend's page has Join when Steam gives a way into their game and the game is installed. Join starts the game with
  the words Steam gives for it. A game already running does not hear a Join.
- The page is a chat: the recent messages, the newest at the bottom, over the line to write on. Up on that line scrolls
  back; a message that comes then waits behind New messages. A message Steam did not take stays, with Try again. Nothing
  of them is kept on disk. What is
  read here counts as read on the account's other devices, and the other way round.
- Notifications, from the button on the screen or Settings › System › Notifications: a friend's new message shows in the
  corner, over a game too, with its words or the name alone. Off until it is turned on; the account then stays signed in
  while openSU runs. The Guide menu leads with the message until it is read: Answer opens the conversation over the game.
  Do not disturb, in Quick settings too, shows nothing in the corner, and a friend's page silences that friend alone.
  Nothing shows while a guest's stream has the screen.
- Friends see you as: Invisible until another is picked, so opening the screen tells nobody anything. Online and Away
  hold while openSU follows the friends.

The screen signs in to Steam once when it opens and follows the friends for ten minutes after it closes, so opening it
again costs no second sign-in. When Steam refuses for signing in too often, it says so and has Try again.

## Downloads

Guide › Downloads lists every download openSU knows of: Steam's queue (its updates too), the Epic,
GOG or Steam install started from openSU, an emulator, core, shader pack or romset listing
download, the Wine runners openSU keeps, and the games copied from a paired openSU, each
with its progress and state. Steam's downloads
can be paused and resumed (the whole queue, as in Steam), started now, moved and removed; the
others can be cancelled. Finished downloads stay listed until openSU quits or Clear finished, at
the top of the list, takes them off; one that runs again comes back. While anything on it
downloads or waits to, a Downloads badge shows in the top bar after the launchers, ringed with how
far it all is (spinning when nothing measures it); a click on it opens the page. While a game
installs, its page's Install reads **Installing** with how far it is, and pressing it opens
Downloads.

## Updating games

When the library loads, openSU checks which installed Steam, Epic and GOG games have an update: a
small arrow on the tile marks them, and their details page and tile menu offer Update. Nothing
updates by itself, and launching a game with an update starts the installed version. Epic games
update through `legendary update`, GOG games in the folder they were installed to
(a Linux build through `gogdl update`), and a Steam game's update is put on Steam's own queue. An update is refused while the
game runs or another install, update or uninstall is under way, and shows on the Downloads page.

## Epic and GOG cloud saves

An installed game whose saves Epic or GOG keeps in its cloud syncs them: before it starts the newer
cloud save is taken, after it ends a changed save is given, and the details page's **Saves** says
how they stand with the store (In sync, Newer on Epic, Newer here, Conflict). A save changed both
here and in the cloud since they last synced is never overwritten: **Pick which save to keep**
offers both with their dates, and the save replaced here is copied first into openSU's state folder
under `save-backups/<epic or gog>/<game>/<UTC time>/`. What a store's cloud loses is copied too, into `cloud/<UTC time>/` beside
them: the first time saves from here replace ones there, and when you keep yours over ones that never were here. Without that copy
nothing is replaced. (Epic's own cloud keeps the older ones.)

Epic's go through Legendary; the first time, a game whose save folder Legendary has not set yet gets
the one Legendary works out. GOG's are a game's Windows build's, in the folders GOG names for it in
the Wine prefix it runs in. That prefix is there from its first start, so a game never started here
takes its cloud saves at its second.

## Uninstalling games

An installed Steam, Epic or GOG game's details page (under More) and tile menu (Select) have Uninstall. The
first press says what will go, and a second press removes it; moving to another button cancels.
Steam removes its own games through its own uninstaller; Epic games go through
`legendary uninstall`. A GOG game's folder is deleted only when it is inside the folder openSU gave
`gogdl` for it (`<install folder>/<id>/`); a game recorded anywhere else is only forgotten, its
files kept. Wine prefixes and ROMs are never deleted. An uninstall is refused while the game runs
or another install or uninstall is under way, and shows on the Downloads page while it runs.

## Your own games

Library's Add a game tile picks a Linux program, script or AppImage, a Windows `.exe`, or a shortcut
(`.lnk`, `.url`, `.desktop`), and identifies it (title, platform, Steam app and cover) for you to
confirm. Steam's non-Steam shortcuts and Lutris's games are imported read-only.
A Lutris game, Windows or Linux, is written down whole when it is imported: its program, arguments, folder,
Wine prefix, environment, DLL overrides and Steam app. It then starts without Lutris and is changed here like any
other; the prefix with its saves stays where it is, and the Wine it runs under is [openSU's](wine.md#the-runner).
A Lutris game on an emulator is not offered: its ROM lists itself from a [ROM folder](roms-and-emulators.md).
Games imported by an older openSU, and how the `.exe` files Lutris had start in a games folder, are written down the
same way at the next start with Lutris's files still there. After that Lutris and its folders can go; keep the
Wine prefixes. An imported game Lutris no longer had by then stays listed, says so, and starts once
Change file names its program, in a new prefix. An added game's details
page has Remove from library under More, and its Game settings page Change file. Android has no Add a game.

The same from a terminal or a script, for example a project's install step:

```sh
opensu games add ~/.local/share/applications/mygame.desktop --title "My Game"
opensu games list
opensu games remove own:3
```

`add` takes what Add a game takes, named from its shortcut or files without asking the store, and
prints the game's id and title. Adding a file already added keeps its game, renamed when `--title`
differs, so it is safe to run every time. A running openSU shows the change the next time its
library loads. A game added from a shortcut starts as the shortcut says at that load, so editing its
`Exec` is enough.

Add a game folder, the tile beside it and in Settings › Library, keeps a folder in step with the
library: it is read each time the library loads, so a new file adds a game and a deleted one removes
it. Settings › Library lists each folder with Remove, which forgets that one and leaves its files. On Windows it takes the `.lnk` and `.url` shortcuts in the folder and one `.exe` from each
immediate subfolder; on Linux its `.desktop` entries and programs, and one program, Windows `.exe`s
included, from each immediate subfolder; on macOS its `.app` bundles and those one folder down. A
game is named by its shortcut, else by its folder or the program's version info. Hide game, under More on every game's page, works on
these, and so does Rename (every game has it in Game settings, under Name and artwork); Change file and Remove do not, as the file is what keeps
the game there.

A fan port and the game it is a port of are one entry, the port one of the ways to play it. A port
says which game it is in its `.desktop` entry, or as strings under the same keys in a Mac app's
`Info.plist`:

| Key | Value |
| --- | --- |
| `X-OpenSU-BoxArt` | `<system>/<title>`: the system as a ROM folder of it is named (`psx`, `3ds`) and the libretro-thumbnails name, as `psx/Mega Man X4 (USA)`. The port shows that cover and joins that game. Or a store's game, `steam/<app id>/<title>` or `steamgriddb/<game id>/<title>`, which gives the cover, the wide picture and the logo; without `/<title>` it is art only and joins nothing. SteamGridDB's needs the player's key, and box art found by the title stands in without one |
| `X-OpenSU-Label` | What Play shows, as "Play (Revamped)": at most 24 characters, no platform and no version. A longer one is left out, and without one Play shows what the port runs on ("Play (Linux)") |
| `X-OpenSU-Games` | Only for a port that holds several games: `<slug>:<art>` for each, the art written as for `X-OpenSU-BoxArt` and always with its title, `;` between and after them. It joins each of them, and playing one starts the port with `--title <slug>`, which stating the key promises it takes |
| `X-OpenSU-Online` | Only for a port with the [SDK](../../sdk/port/README.md) and online play of its own: the most players of an online game, as `2`. Its page then has Play online. A port of several games names those that have it, `<slug>:<players>` with `;` between, as `spyro1:2;spyro3:2`; a number alone is for all of them |
| `X-OpenSU-Mods` | The file the game describes its mods in ([format](../../sdk/port/README.md)): absolute, under the home folder (`~/…`, for an AppImage), or relative to the program's folder (an app's Resources on the Mac). openSU then installs its mods. A port of several games names one for each that takes mods, `<slug>:<file>` with `;` between. It works for a game without the SDK too |
| `X-OpenSU-Cover` | The package's own cover, 1200x1800: a picture file, absolute or relative to the program's folder (an app's Resources on the Mac) |
| `X-OpenSU-Wide` | Its own wide picture, 3840x1240 with no title in it, its subject in the [part that always shows](#what-shows-of-a-wide-picture) |
| `X-OpenSU-Logo` | Its own logo, a trimmed transparent PNG about 1280 wide |

The package's own files win over the art it names, and that over a search by title; a cover picked in Choose artwork wins
over all. The games of `X-OpenSU-Games` show the art named for each, not the package's files. The icon stays `Icon`.

A game added from the port's program instead of its entry takes these from the entry in the
applications folder that runs that program. A port that says nothing is looked up in openSU's own list
(`assets/ports.json`). For any other, or to undo a join, the game's Game settings has **Port of** under
Versions, which wins over both. A cover picked in Choose artwork wins over the port's and joins nothing.

Every game installed in `~/.local/share/applications` is listed by itself, with no folder or Add a game: an entry in the
Game category that is not hidden, an emulator, a store client or a shortcut a store made, or one with any of the keys above.
A game listed another way already, by its command or its name, is not listed again.

On Linux the installed Flatpaks that are games are listed the same way, each as a game of its own,
started with `flatpak run` as its menu entry says: an app in the Game category, not an emulator
(Emulator category) and not a store client or launcher such as Steam, Lutris, Heroic or Prism Launcher
(whose controller mode, "Prism Launcher (Controller)", is listed). Uninstall
it and its game goes.

What is left out: installers and uninstallers, redistributables, DirectX and .NET setups, updaters
and patchers, crash reporters, anti-cheat, and store clients that only start other games. The rule
is `library::folder::notAGame`: a whole word of the name (so `Crash Bandicoot` stays and
`UnityCrashHandler64` goes), a tool's name anywhere in it, or a store client's exact name.

### What shows of a wide picture

A wide picture fills its place and loses what sticks out. Showcase keeps a little right of the middle, Split the middle. Of
a 3840x1240 picture, at the default icon size:

| Window | Showcase shows x | Split shows x |
| --- | --- | --- |
| 4:3 | 1104 to 3104 | 983 to 2857 |
| 16:10 (1280x800) | 876 to 3256 | 742 to 3098 |
| 16:9 | 681 to 3386 | 534 to 3306 |
| 21:9 | 240 to 3680 | 108 to 3732 |
| A phone on its side, 20:9 | 241 to 3679 | all, y 125 to 948 |
| A tablet upright, 10:16 | 1424 to 2891 | all, y 192 to 793 |
| A phone upright, 9:20 | 1726 to 2690 | all |

- What matters stands inside **x 1110 to 2850, y 130 to 940**: every sideways window shows that.
- The face or figure itself stands inside **x 1730 to 2690, y 200 to 790**, which upright screens show too.
- The rest is scenery that may be cut. The picture's lower part lies under covers and words, and Split fades it out from
  62% down. Covers shows the picture only blurred.

## Artwork and SteamGridDB

Covers come from Steam's CDN, the stores, gamesdb and the libretro thumbnails, none of which needs a
key. A game you added looks in order: the Steam app it matches, by the id on record or a store title
exactly its own; box art of exactly its title from libretro-thumbnails on the systems PC games reach
(PlayStation 1 to 3, Dreamcast, GameCube, Wii, Xbox, Xbox 360, PSP); then its own icon, drawn small in
the middle of the tile: from the `.exe`, the icon a `.lnk` or `.desktop` names, an `.ico` beside the
program, or a macOS `.icns`. A wrong cover is worse than the icon, so box art has to be sure:
`artwork::confidentMatch` wants two words or more besides "the" and "and", no brackets in the title,
the exact title, and never a demo, beta, prototype, hack, pirate, unlicensed, aftermarket or homebrew
release. Match a different game offers, for anything else, Steam apps, those systems' box art and that of
Nintendo's older consoles (NES to DS), which a fan's port may bring to the PC. It drops the name's last
word only when none of them has the whole name.

With a SteamGridDB key, a cover Home's square tiles would crop or letterbox is replaced by SteamGridDB's square one
(the original stays on disk), a game with nothing else gets one by its title, and a game's Game settings
page offers Choose artwork, a picker of
SteamGridDB's covers kept per game.
A title takes SteamGridDB's art only from the game of that name, spelt another way or without its edition; when it has
other games alone, the game keeps what it has.

![A details page with its SteamGridDB cover](../screenshots/details.webp)

Settings › Library › Artwork › Connect SteamGridDB gets the key through the Steam login. With fumarole signed
in, openSU signs in to SteamGridDB with fumarole's Steam web login over plain HTTP and reads (or
makes) the key: no Steam client, no browser, nothing to confirm. Otherwise, in Managed and
Isolated modes openSU opens SteamGridDB's Steam sign-in in Steam's own browser (Big Picture),
makes the API key if there is none and reads it; you only confirm Steam's Sign In page. In Normal
mode that needs the desktop Steam's DevTools (`-cef-enable-debugging`); otherwise, and with no
Steam, openSU opens your browser and Enter a key takes the key with the on-screen keyboard. The key
is kept in the desktop keyring (or a file only you can read, with `OPENSU_SECRET_STORE=file`), never
logged or shown in full; Disconnect forgets it.

## Giveaways

Library's Giveaways tile lists the free-to-keep offers from Epic, GOG and Steam, read in the
background, with art, store, when each ends and whether you own it already. Claim opens the
store's page (Steam's in Big Picture when openSU's Steam runs). With the Epic Games plugin on, Claim on an Epic game opens its
order in openSU's own browser instead: place the order, close the page, and the game is in Library.
