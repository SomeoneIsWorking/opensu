---
id: 225
title: Home shows one blank focused cell at startup and with nothing installed
status: resolved
created: 2026-12-05
updated: 2026-12-23
---

# Home shows one blank focused cell at startup and with nothing installed

Status: fixed.

The player, 2026-12-05 (Mac, screenshot of Home: an empty grey tile with the focus ring at the left,
no title, nothing else): the app looks like this at startup, and probably with nothing installed too; both are problems.

Two problems:

- At startup, before the library has loaded, Home draws the empty grid's one focus cell instead of
  showing that the library is loading.
- With nothing installed, Home shows the same blank cell instead of saying so and offering what to
  do next (Add a game, the stores).

The blank cell is `HomeLayout::slotsFor`'s single slot that an empty grid keeps for focus.

## Fix

`HomeGrid` paints no focus tile when it has no tiles, and its heading shows the note `ShellApp`
sets: none while a source loads (the spinner shows it), "Nothing here yet" otherwise.
With nothing installed and nothing loading, `library::homeShelf` gives the add tiles.

Shown on the Mac 2026-12-06 (hidden run, caches moved aside): main drew the blank focused tile for
the first 3.6 s; the fix draws no tile and "Loading your library" until the 364 games land at 3.8 s,
then Snakebird, Dust and The Big Catch. The nothing-installed screen was not run: a hidden run with an empty
`XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME`, `POST /tab home`, then `/frame.png` must show
the add tiles and no blank focused cell.

Since 2026-12-08 the loading Home shows a spinner alone in the middle of the screen
(`library-loading-visual.md`).

Shown 2026-12-23 in a hidden run on Fedora, 0.7.2-619, with an empty profile and every integration off: Home
shows the Add tile, focused, and no blank cell.
