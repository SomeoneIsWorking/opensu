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
   use the portal (GTK, Qt). On a desktop such as KDE the desktop's own dialog stays.
3. Windows games: `comdlg32` and the shell's file dialogs in openSU's own Wine ask openSU's picker, with paths turned into
   drive letters. Android's Wine gets the same, where `WindowsGameActivity` shows the picker.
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
- The chooser shows on the PC the game runs on. A guest of remote play does not see it.
- Extra options a program adds to its dialog (the portal's `choices`) and its word for the button are not shown. Files
  whose name starts with a dot are not listed; their path can be typed.

## Windows games: how Wine asks openSU (step 3, decided 2026-12-25, being built)

One way for every place openSU runs a Windows game: its session, a desktop such as KDE, and Android. No session bus and no
Java call is needed, so Wine holds one implementation.

- openSU listens on a Unix socket in its runtime folder (the app's cache folder on Android) and names it to the Windows games
  it starts in `WINE_FILE_REQUESTS`. A Wine without the change ignores the variable and shows its own dialog.
- Wine side, in the Wine fork both `wine-opensu` and `wine-android` build: `GetOpenFileName`, `GetSaveFileName`, the item
  dialogs (`IFileOpenDialog`, `IFileSaveDialog`) and `SHBrowseForFolder` send the request (kind, title, start folder, name,
  filters, several, must exist) and wait while the game's windows stay alive. Paths cross as Unix paths and are turned into
  drive letters by Wine. A dialog with a template of the game's own, or a socket that does not answer, gets Wine's dialog.
- openSU's side feeds the same `host::FileRequests` queue and chooser the portal uses, on every platform with that socket.
  A request ends when its connection closes. On Android the chooser comes to the front and the game returns after it.
- Step 4 then remains for Proton, other Wines, and dialogs a game draws itself.

## openSU on a desktop

There openSU does not answer. A game it starts asks the desktop's portal, and on KDE gets KDE's dialog: a window of the
desktop, made for a mouse. It has no parent, because the game's window is on openSU's own stage and the desktop does not
know it, so it can come up behind openSU's window, and a full-screen openSU hides it from a player with a controller.

Proposal, not built: openSU gives the games it starts a session bus address of its own, through the `xdg-dbus-proxy` fork
that Isolated Steam's bus already uses. The proxy passes everything to the desktop's bus except
`org.freedesktop.portal.FileChooser`, which goes to openSU and its chooser. The fork has to learn to send one interface
elsewhere. The desktop's portal, its settings and every program openSU did not start stay as they are. The other clean way,
a second portal under openSU on a private bus, would cut the games off from the desktop's keyring, notifications and media
keys, and is not proposed.
