# Windows games, Wine and Proton

On Linux, the Windows builds of GOG and Epic games (and Windows `.exe` files added with Add a game)
run under a Wine runner openSU picks. Steam games keep the compatibility tool chosen in Steam. On
Windows openSU runs a store's Windows builds itself. On macOS a game's Windows build runs under
openSU's own Wine, the newest GE-Proton build for macOS from `SomeoneIsWorking/geproton-mac`, and
neither umu-launcher nor its database is fetched there. That build runs under Rosetta. On macOS 26.4 or
later Settings › Runners › Wine › Get the arm64 Wine downloads one that does not need it, to pick as the Wine runner;
openSU then keeps it up to date in place of the Rosetta build.

![Settings › Runners › Wine](../screenshots/settings-wine.webp)

## The runner

Settings › Runners › Wine › Wine runner is Automatic by default: the first that can run of openSU's own
newest GE-Proton, Steam's newest Proton, and the system `wine`. The row shows what
Automatic comes to now and why. It can be set to any runner found instead, and a game can be pinned
to one of its own; Wine builds in Lutris's folder are among those to pick, never Automatic's. A launch
never waits for a download.

GE-Proton and umu-launcher are openSU's own, under `<data>/opensu/wine/`: downloaded in the
background while GOG or Epic is signed in, checked at start, every day and on Check for GE-Proton
now, verified against their published SHA-512 and SHA-256, and shown on the Downloads page. Keep
GE-Proton up to date removes all but the newest two builds, unless a running game, the runner pick
or a pinned game keeps one. Test the runner starts a small Windows program with it. Play on a Windows game
while openSU has no runner yet but is downloading GE-Proton opens Downloads on that download, and
the game can start once it is in.

A Proton build runs through umu-launcher. GE-Proton's per-game fixes (protonfixes) reach the game
from openSU's own copy of them, since Proton applies its own only to a launch that waits for every
other game in the prefix to end: environment, DLL orders, CPU limit and arguments at every launch, and
what a fix changes in the prefix (winetricks verbs, registry entries, copied files) once, before the
game's first start, by GE-Proton itself. That start needs the internet for a verb, can take minutes,
and is refused while another game runs in the prefix. A game is found by its GOG product id or Epic
app name in the umu database (a local copy is fetched with the GE-Proton check), a Steam game or an
added one matched to Steam by its app id. Valve's own Proton builds have no such fixes and get none. Plain
Wine runs the game directly.

openSU's own Wine build, `openSU Wine <version>`, is an option there once its folder
(`wine-opensu-<version>`) is in `<data>/opensu/wine/runners/`; nothing downloads it yet. It is
GE-Proton's Wine with DXVK and VKD3D-Proton built in, so a game starts without umu-launcher, its container or
Proton's script. Automatic never picks it. A Steam game fumarole runs starts under it too. Every game gets its fix from
the data the build carries: its settings at every launch, and what the fix installs in the prefix
(winetricks verbs, registry entries) once, before the first start, which needs the internet and can take
minutes. That first start is refused while another game runs in the prefix. A fix that also copies files or
replaces the program is applied in part, and the log says what was left out.

Runners and runtimes lists every runner and runtime with where it came from, its size and how many
games use it (a Steam game counted by Steam's own choice), each with a page of its games and pins.

## Prefixes

Every such game shares one prefix, `$XDG_DATA_HOME/opensu/wine-prefix`. A game's details page has
Wine prefix: switch it to Own and that game gets
`$XDG_DATA_HOME/opensu/wine-prefixes/<store>-<id>` instead. Plain Wine never runs in a prefix
Proton made (Proton links its own DLLs into it); it gets the same path with `.plain-wine` added.
Whichever Wine runs a game, its saves are in one folder: `users/steamuser` and `users/<your login>` in the
prefix are the same. A prefix that had one of each keeps the newer of two files, the older beside it as
`<name>.older-<login>`, and what is left of the second folder as `<login>.before-joined`. A Wine for another
processor cannot open the prefix (on a Mac the arm64 Wine and the Rosetta build); it gets the same path
with `-arm64` or `-x86_64` added, with the same saves and the games' registry settings.
openSU's own Wine build runs in the same prefix as GE-Proton: its
first game there takes Proton's files out of the prefix's Windows folder and writes its own, which takes
several seconds once. The saves, the registry and what was installed there stay. GE-Proton picked again sets
the prefix up for itself as it does after an update. The two do not run in one prefix at the same time: a
second game is refused until the first is closed. fumarole's prefix is taken over and given back the same
way. Uninstalling a game never deletes a prefix. A Steam game fumarole runs is in fumarole's own prefix,
so its details page has no Wine prefix row.

A game imported from Lutris, and an `.exe` in a games folder that Lutris had, stay in the prefix Lutris kept
them in, which holds their saves: openSU never moves or copies it, and runs them there under its own runner.

Proton updates a prefix the first time another build runs in it, which takes several seconds. openSU
does this in the background for the shared prefix and fumarole's, after it installed a GE-Proton and
at start, when their games would now run under another build than the last one there, openSU's own Wine included. It waits while
a game runs or a runner downloads. A game started during the update waits for the rest of it and
plays in the same session. A game's own prefix is updated when that game starts.
