---
id: 549
title: A game that asks for a file or folder gets openSU's own picker
status: in-progress
created: 2026-12-25
---

Asked on 2026-12-25: what happens on a PC, for example in session mode, when a game asks the player to pick a file or a
folder? It has to be covered.

## Before openSU answered

Tried on 2026-12-25 with the test program (`tests/file_requests`) on a session bus of its own:

- With neither a portal nor `zenity`, SDL3's dialog fails ("File dialog driver unsupported") and a raw portal call is told
  that nothing provides `org.freedesktop.portal.Desktop`. In openSU's session on the OS image the portal is installed but
  does not start: its unit asks for `graphical-session.target`, which only a desktop reaches.
- With the portal running and no backend for the session's desktop name, SDL3 gets "cancelled" and the portal call
  "ended", at once: the player sees nothing at all.
- With `zenity` and no display it can reach, SDL3 reports a choice whose path is empty.

A Linux program that draws its toolkit's own dialog, and a Windows program under Wine or Proton, opens a second window made
for a mouse (steps 3 and 4).

## Design

1. A test program for each kind of request (open one, open several, save, folder, filters, cancel), run in the session
   first, to see what a player gets today and to stay as the test.
2. openSU is the session's portal backend for `org.freedesktop.impl.portal.FileChooser` and answers with its own picker over
   the game: start folder, filters, several files, a name to save under, Cancel. Programs started in the session are told to
   use the portal (GTK, Qt). On a desktop the games openSU starts ask it as well; the desktop's own dialog stays for every other program.
3. Windows games: `comdlg32` and the shell's file dialogs in openSU's own Wine ask openSU's picker, with paths turned into
   drive letters. Android's Wine gets the same, where the shell shows the picker over the game.
4. A Wine or Proton that openSU does not make, or a dialog a game draws itself: the dialog is shown whole over the game, the
   controller moves the pointer and the keyboard button is at hand, so it can always be answered or cancelled.
   SDL3 programs, the ports such as Zelda 3D among them, call `org.freedesktop.portal.FileChooser.OpenFile` on the session
   bus (`directory=true` for a folder) and, only without that interface, a `zenity` from PATH (`--file-selection
   --directory`); answering the portal is enough for them.
5. It works from start to end with a controller alone, which is what a player has in the session. The picker starts where
   the player's files are: the game's folder, home, drives that are plugged in.

## Built: steps 1, 2 and 5 on Linux

- openSU serves `org.freedesktop.impl.portal.FileChooser` in its own session (`host::FileRequests`) and starts the system's
  `xdg-desktop-portal` there (`session::PortalFrontend`), told that the desktop is `opensu`. The two files that name openSU
  as the backend are in `assets/portal`, read by that portal alone: nothing is installed in the system, and the OS image
  needs only `xdg-desktop-portal`, which Fedora Kinoite brings. A player's own `~/.config/xdg-desktop-portal/portals.conf`
  still wins over them.
- The chooser names the game that asks and shows over it. It starts at the folder the program gave, else the game's, else
  home; Go to lists the game's folder, home and the drives that hold something. Several requests wait for each other. A
  request its program takes back, or whose program ends, closes. Several files to save never replace one: a taken name gets
  a number.
- The games openSU starts there get `GTK_USE_PORTAL=1` and `QT_QPA_PLATFORMTHEME=xdgdesktopportal`; a game's own
  environment setting wins. SDL3 asks the portal by itself.
- `/files/request` on the control channel shows and answers a request
  ([environment.md](../guide/environment.md#control-channel)).
- `uv run --frozen python -m tools.file_requests` proves the whole path: a hidden openSU on its own bus and home, the test
  program as its games, each kind of request answered on the chooser and compared with what the program was told.

Limits:

- A Steam game gets the Steam client's environment, so one that uses GTK or Qt for its dialog draws its own; one on SDL3
  asks openSU. Isolated Steam's session bus passes the keyring alone, so its games reach no portal.
- Extra options a program adds to its dialog (the portal's `choices`) and its word for the button are not shown. Files
  whose name starts with a dot are not listed; their path can be typed.

## Built: Windows games under openSU's own Wine (step 3)

Before: Wine's own dialog, a small window for a mouse, in front of the game with a pad that cannot reach it.

One way for every place openSU runs a Windows game: its session, a desktop such as KDE, and Android. No session bus and no
Java call is needed, so Wine holds one implementation.

- openSU listens on a Unix socket of the player's own in its runtime folder (the app's cache folder on Android) and names it
  to the games it starts in `WINE_FILE_REQUESTS`. The lines are in
  [wine_file_requests.hpp](../../src/host/wine_file_requests.hpp); each one is checked as untrusted. The requests join the
  portal's in one queue, with the same chooser and the same `/files/request`.
- In the Wine fork `shell32` holds the asking side, and `GetOpenFileName`, `GetSaveFileName`, the item dialogs
  (`IFileOpenDialog`, `IFileSaveDialog`) and `SHBrowseForFolder` use it. Title, start folder, name, filters, the extension a
  name gets, several files and the questions before replacing or creating come from the game. Paths cross as Unix paths, and
  the game gets drive letters.
- The game's windows go on while it waits, disabled as under a dialog. A game that quits takes its request back.
- Wine's own dialog shows as before when a game puts controls of its own in it (a template, `IFileDialogCustomize`), when it
  asks for a computer or a printer, and when no socket answers: at once without one, after 3 s when one is silent.
- On Android the shell comes to the front with the chooser and the game returns after it, as with the Guide menu.
- While a game is in front there, openSU's loop turns four times a second to hear it. Before, `ShellWindow::pollEvents` slept
  until the next Android event, so no request was ever answered.
- Shown on the tablet on 2026-12-25 (Wine for Android 11.22-5), the test program running beside LIMBO on its desktop: a folder
  (64 bit), a cancel with B and a file (32 bit). The chooser came up after about 1.5 s, the program got the right answer and
  answered its messages all the while, and the game's screen was in front again. The chooser also came back after a trip to
  the launcher. The folder was picked through `/files/request`. Not shown there: a game that asks by itself.
- The change is on the branches `android` and `geproton-opensu` of the Wine fork. A player gets it with the next build of the
  APK and of `wine-opensu`.
- `uv run --frozen python -m tools.file_requests --wine WINE --mingw LLVM_MINGW` runs a 32 and a 64 bit Windows program
  through each kind of dialog, a cancel, a buffer that is too small, a game that quits, and the times Wine's dialog has to show.

Limits:

- A hook procedure is not called, so a game that checks the file there (`CDN_FILEOK`) is not asked. `IFileDialogEvents` are.
- Several files from different drives in one choice fail with `FNERR_INVALIDFILENAME`. `IFileDialog::Close` does nothing
  while the player chooses.
- On Android the chooser reaches only what the app may read. A player who leaves openSU for the launcher while the chooser is up
  gets the game and the chooser over it again when openSU comes back.
- On Android the item dialogs do not start in a folder the game names by its `Z:` path, but in the game's own. Probably because
  Wine's shell looks each part of the path up in its parent, and an app may not list `/data`. `GetOpenFileName` starts where
  it was asked to.
- When the program that asks is not the game itself, a full-screen Direct3D 9 game may stay minimised after it: wine-android's
  issue 0029.
- Step 4 remains for Proton, other Wines, and dialogs a game draws itself.

## Built: openSU on a desktop

A game openSU starts there asked the desktop's portal, and on KDE got KDE's dialog: a window made for a mouse, without a
parent, because the desktop does not know the game's window on openSU's stage. It could come up behind openSU's window, and a
full-screen openSU hid it from a player with a controller.

- openSU gives the games it starts a session bus address of its own (`session::GameBus`): its `xdg-dbus-proxy` fork, run with
  `--route`. The proxy passes everything to the desktop's bus except `org.freedesktop.portal.FileChooser`, which goes to
  openSU's own name there, `io.github.someoneisworking.opensu.Files`. The desktop's portal, its settings and every program
  openSU did not start stay as they are.
- `host::FileChooserObject` answers there in the portal's place: the request's object at once, the answer in its Response
  signal. The proxy puts the asking process in the call's path, since the bus knows only the proxy's, and gives what openSU
  sends the portal's bus name, which GTK, Qt and GLib programs check.
- When openSU's side is not on the bus the call goes to the desktop's portal as before.
- Games started through Steam or in a Flatpak keep the desktop's bus: Steam outlives openSU, and a Flatpak sees other files,
  which only the desktop's portal can hand it.
- GTK programs get `GTK_USE_PORTAL=1`, Qt ones under KDE `PLASMA_INTEGRATION_USE_PORTAL=1`, so they keep the desktop's look.
- `uv run --frozen python -m tools.file_requests --desktop` runs every kind of request that way, beside a desktop portal whose own
  dialog nobody answers. The routing has its own test in the fork (`tests/test-proxy.c`, `/route`).

Limits:

- SDL3 looks at the desktop's portal to see whether it can ask for files. On a desktop whose portal has no file dialog it does
  not ask, and openSU hears nothing.
- When openSU's side leaves the bus while its chooser is up, as in a crash, the game gets no answer.

A second portal under openSU on a private bus was not taken: it would cut the games off from the desktop's keyring,
notifications and media keys.

## Built: a game played from another openSU

- The player who plays the game over remote play is asked there, on the same card; the note names the host, since the files are the
  host's. When that player leaves, or their openSU cannot be asked, the request shows on the host.
- The host tells the guest that its game asks (`/lan/play/files`). The guest's card sends each step (`/lan/play/files/step`) and shows
  how the choice stands on the host afterwards, so the host alone lists, checks and answers. It takes steps only from the openSU whose
  player started the game, and only while the request waits.
- A guest from before this does not know the message, so the request shows on the host as before.
- Tested in `file_request_controller_test`, both sides joined by the messages.

Limits:

- While its game asks, that player sees the names of any folder on the host, as at the host's own screen.
- A second guest who joined the game is not asked.

## Ports ask only the system (2026-12-29)

The player wants openSU to handle file selection, and the ports are dropping their own file lists. What is left here comes
before other new features, in this order:

1. A port's request in the Ally's real login session, seen there; so far only hidden runs. The first real port, Zelda3D: Revamped 0.15.0,
   was run on 2026-12-29 in a hidden openSU on Fedora, on a bus of its own: "Choose the folder" brought up openSU's chooser, the folder
   picked there came back, and the port went on with the games in it; cancelled, it stayed on its page. Left: the user's look on the Ally.
2. openSU on a desktop: built, above. Left: the user's look on KDE.
3. A guest of remote play answers the chooser of the game they play: built, above. Left: a look on a real stream between two devices.
