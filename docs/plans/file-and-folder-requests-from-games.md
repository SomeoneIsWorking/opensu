---
id: 549
title: A game that asks for a file or folder gets openSU's own picker
status: planned
created: 2026-12-25
---

Asked on 2026-12-25: what happens on a PC, for example in session mode, when a game asks the player to pick a file or a
folder? It has to be covered.

## Today

Nothing in openSU or openSU OS handles it. openSU has a picker that works with a controller, touch and mouse
(`src/app/path_editor.*` on the chooser), used only for its own settings. What each kind of request does in the session
has not been tried yet:

- a Linux program that asks through the desktop portal (`org.freedesktop.portal.FileChooser`; SDL's dialogs, Flatpaks,
  toolkits told to): the image sets up no portal backend for the session;
- a Linux program that draws its toolkit's own dialog: a second window over the game, made for a mouse;
- a Windows program under Wine or Proton: Wine's own dialog, a second window made for a mouse.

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
