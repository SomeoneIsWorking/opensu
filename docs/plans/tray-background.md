# Painted Wall in the system tray

Asked 2026-12-01 (device not stated): "I'm using this remote most of the time so maybe there
should be like a system tray thing where it can run it background".

## What it does

- On the desktop, Painted Wall can run with no window: a tray icon shows it is there, and it keeps
  serving its library and remote play to the player's other devices.
- The tray icon's menu opens the window again and quits Painted Wall.
- Closing the window leaves Painted Wall running in the tray instead of ending it.

## How it works

- `app/shell_tray` makes SDL's tray (a StatusNotifierItem through libappindicator on Linux) once
  the window shows, where the session can hide the window and not for `--hidden`.
- Hiding is the session's: inside Painted Wall's nested Gamescope, the fork's root property
  `GAMESCOPE_NESTED_HIDDEN` keeps the Gamescope window unmapped on the desktop while it composites
  on (`session/nested_window_hiding`); on Windows and macOS, `SDL_HideWindow`. A game that takes
  focus while hidden does not bring the window back.
- `ShellWindow` tells the window's own close (`takeWindowClose`) from a quit; SDL's quit on the
  last window's close is off.

## State

- Built and shown on fedora (KDE Plasma, nested Gamescope) 2026-12-01, driven through the tray's
  own D-Bus menu and KWin: the icon registers with the watcher; Hide unmaps the Gamescope window
  (KWin lists none) and the menu then reads Show Painted Wall; while hidden the control channel answers,
  Gamescope's composite still draws the home screen, and Zuma Deluxe started then reached its menu
  with nothing on the desktop; Show brings the window back; KWin closing the window puts it in the
  tray with Painted Wall still running; Quit Painted Wall ends the session.
- Not checked: Windows and macOS (`SDL_HideWindow`), and a desktop without a tray host.
- Open: two of the first three launches on fedora took a SIGTERM while GTK opened Gamescope's
  Wayland socket for the tray (in a `dconf worker` thread), and Painted Wall quit; both came within two
  minutes of restarting KDE's `kded6` after a system update, and none of the eight runs after did.
  The sender is not traced yet.
