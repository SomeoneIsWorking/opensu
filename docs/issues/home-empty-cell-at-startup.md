---
id: 225
title: Home shows one blank focused cell at startup and with nothing installed
status: open
created: 2026-12-05
updated: 2026-12-08
---

# Home shows one blank focused cell at startup and with nothing installed

Status: fixed (startup); nothing-installed not shown in the product.

The player, 2026-12-05 (Mac, screenshot of Home: an empty grey tile with the focus ring at the left,
no title, nothing else): "app looks like this on startup and also if you have nothing installed I
guess, both individual problems".

Two problems:

- At startup, before the library has loaded, Home draws the empty grid's one focus cell instead of
  showing that the library is loading.
- With nothing installed, Home shows the same blank cell instead of saying so and offering what to
  do next (Add a game, the stores).

The blank cell is `HomeLayout::slotsFor`'s single slot that an empty grid keeps for focus.

## Fix

`HomeGrid` paints no focus tile when it has no tiles, and its heading shows the note `ShellApp`
sets: "Loading your library" while a source loads, "Nothing here yet" otherwise.
With nothing installed and nothing loading, `library::homeShelf` gives the add tiles.

Shown on the Mac 2026-12-06 (hidden run, caches moved aside): main drew the blank focused tile for
the first 3.6 s; the fix draws no tile and "Loading your library" until the 364 games land at 3.8 s,
then Snakebird, Dust and The Big Catch. The nothing-installed screen was not run.

Since 2026-12-08 the loading Home shows an unfocused placeholder tile with a spinner in that slot
(`library-loading-visual.md`).
