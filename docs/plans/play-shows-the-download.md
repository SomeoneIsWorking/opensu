---
id: 534
title: Play on a game that still downloads shows how far it is
status: in-progress
created: 2026-12-24
---

# Play on a game that still downloads shows how far it is

Asked for on 2026-12-24 on the HONOR 600: pressing Play while the game, or the Wine it needs, is still downloading
should open a dialog with that download's progress, instead of a line at the bottom or a jump to Downloads.

## Design

- One dialog on the game's page: the game's title, what is downloading now (Wine, then the game), its bar, the size,
  speed and time left, moving while it is open.
- Wine first, then the game: the same dialog goes from one to the other.
- "Hide" closes it and leaves the download running; "Cancel download" ends it. When the download is done while the dialog
  is open, its button becomes "Play".
- A failed download says why there, with "Try again".
- Every way of starting a game opens it: the game's page, Home, the search and the control channel.

## Progress

- Built 2026-12-24: `src/app/download_wait.*` owns the dialog for every way of starting a game; `tests/app/download_wait_test.cpp`
  goes from Wine to the game to Play, and through a failure, on the PC. Not yet seen on a device.
