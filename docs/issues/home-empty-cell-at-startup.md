# Home shows one blank focused cell at startup and with nothing installed

Status: open.

The player, 2026-12-05 (Mac, screenshot of Home: an empty grey tile with the focus ring at the left,
no title, nothing else): "app looks like this on startup and also if you have nothing installed I
guess, both individual problems".

Two problems:

- At startup, before the library has loaded, Home draws the empty grid's one focus cell instead of
  showing that the library is loading.
- With nothing installed, Home shows the same blank cell instead of saying so and offering what to
  do next (Add a game, the stores).

The blank cell is `HomeLayout::slotsFor`'s single slot that an empty grid keeps for focus.
