---
id: 129
title: openSU in the system tray
status: done
created: 2026-12-01
updated: 2026-12-27
---

# openSU in the system tray

Asked 2026-12-01 (device not stated): with this remote used most of the time, a system tray icon so it can run in the background.

## What it does

- On the desktop, openSU can run with no window: a tray icon shows it is there, and it keeps
  serving its library and remote play to the player's other devices.
- The tray icon's menu opens the window again and quits openSU.
- Closing the window of a device that hosts games leaves openSU running in the tray.

## How it works

- `app/shell_tray` makes SDL's tray (a StatusNotifierItem through libappindicator on Linux) once
  the window shows, where the session can hide the window and not for `--hidden`.
- Hiding is the session's: `SDL_HideWindow` on the desktop, where games run on the stage whether
  the window shows or not. A game that takes
  focus while hidden does not bring the window back.
- `ShellWindow` tells the window's own close (`takeWindowClose`) from a quit; SDL's quit on the
  last window's close is off.

## State

- Built and shown on fedora (KDE Plasma, nested Gamescope) 2026-12-01, driven through the tray's
  own D-Bus menu and KWin: the icon registers with the watcher; Hide unmaps the Gamescope window
  (KWin lists none) and the menu then reads Show openSU; while hidden the control channel answers,
  Gamescope's composite still draws the home screen, and Zuma Deluxe started then reached its menu
  with nothing on the desktop; Show brings the window back; KWin closing the window puts it in the
  tray with openSU still running; Quit openSU ends the session.
- Not checked: Windows and macOS (`SDL_HideWindow`), and a desktop without a tray host.
- Open: two of the first three launches on fedora took a SIGTERM while GTK opened Gamescope's
  Wayland socket for the tray (in a `dconf worker` thread), and openSU quit; both came within two
  minutes of restarting KDE's `kded6` after a system update, and none of the eight runs after did.
  The sender is not traced yet.

## Closing the window (2026-12-23)

Closing the window keeps openSU in the tray only while it hosts games for other devices; otherwise
it ends openSU ([game-server-toggle](game-server-toggle.md)).

Done 2026-12-23 for Linux, shown above. The stray SIGTERM has not come back since 2026-12-01. On
Windows the tray is SDL's own and has not been looked at.

## Only while hosting (2026-12-27)

The icon is there only while Host games for other devices is on, and never on the Mac, where closing the window hides openSU and
the Dock shows it again ([issue 589](../issues/tray-icon-only-while-hosting-on-linux.md)). `app/window_away` owns it.
