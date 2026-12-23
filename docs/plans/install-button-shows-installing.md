---
id: 174
title: Install shows that the game is installing
status: done
created: 2026-12-03
updated: 2026-12-23
---

# Install shows that the game is installing

Asked 2026-12-03 (ROG Ally, photo of Roboquest's details page, Install with a red toast "Roboquest
is still installing"): the Install button could show that it is installing instead of an error on a press, and perhaps open Downloads when pressed

## Status

Built 2026-12-03 (`d9328b11` follow-up). `DetailsController::start` opens Downloads (hook
`openDownloads`) for a game that is not installed while `Hooks::installing` has its progress, which
the shell reads from the Downloads board (`DownloadsBoard::installing`, `percentOf`); the top
button and More's Install read "Installing · 42%" (`GameSettingsView::installing`). Covered by
`details_page_flow`'s `installShowsItsInstall`; not yet seen on a real install.

## Asked for

- While the game installs, the Install button says so (and how far it is) instead of refusing
  with a toast when pressed.
- Pressing it then opens Downloads.

Shown 2026-12-23 in a hidden run on Fedora with a stand-in fumarole: the button reads "Installing · 9%", the
page's Downloaded line "360.0 MB of 3.7 GB · 49 s left", and pressing the button opens Downloads on that game,
which stays open when the install ends.
