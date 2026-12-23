---
id: 309
title: Every game list puts running games first, then favourites, then the rest
status: done
created: 2026-12-15
updated: 2026-12-23
---

# Every game list puts running games first, then favourites, then the rest

Asked 2026-12-15 (Fedora PC): all game lists should order games as running ones first, then
favourites, then the others.

## Design

- One ordering rule, owned by the library query that every list (Home shelves, a console's or
  folder's list, search results, the layouts of plan 294) already goes through: three bands, running
  (here or on a paired device, the state plan 308 shows), favourites, the rest; the list's chosen
  sort orders each band.
- A game that starts or stops moves band without the list losing the player's place: the focus stays
  on the game it was on.
- Asked the same day: a running game appears on Home whatever else would keep it off (filters,
  hidden games, the page's console or folder, a remote copy), first in its band, until it stops.
- Asked the same day: the library can be opened during a game. Today the Guide in a game offers no
  Home, Library or Search (`GuideMenuController::places` shows them only outside a game); in a game
  it offers them too, the game keeps running behind, and the running game leads Home and is one
  press from Resume.

## How it is built

- `library::visibleShelf` takes the running games (`RunningGames`: `here`, filled by `ShellApp`
  from the launch, and `paired`, which plan 308 fills) and orders every list's game tiles in three
  bands (`Band`): running, favourite (the Favourites folder holds the title), the rest; a stable
  sort, so the list's own sort and search ranking stay inside each band, and folder, console and
  Add tiles keep their places.
- On Home (no search, no folder open) each running game's tile is put first, taken from the
  catalogue when a filter, a hidden mark or Home's choices left it out.
- A launch and a game's end refresh the shelf in place (`HomeGrid::updateShelf`), which keeps the
  focus on the tile it was on.
- In a game the Guide offers Home, Library and Search after the game's rows. Picking one covers the
  game with the home screen (`ui::Shell::setLibraryOverGame`): the game keeps running, its frames
  are not imported while covered, openSU's overlay takes the input (`OverlayMode::Interactive`),
  and Resume in the Guide, or Play on the running game, takes the library down and gives the game
  the input back. `/state` says `libraryOverGame`.

## Progress

- 2026-12-15 (Fedora, nested Gamescope, throwaway profile with six desktop-entry games, one of them
  `vkcube`): Add to Favourites put Zephyr Run before A to E on Home sorted by name; launching Cube
  Runner, then Guide › Library and Home showed the library over the running cube with Cube Runner
  first; Hide game on it kept it first ("Cube Runner hidden"); Guide › Resume showed the cube
  turning on; after Close it was gone from Home and Zephyr Run led the games again.
- Cost, same walk (`[perf] shell loop`, instructions per pass, p50): Home 0.94 M, the game in view
  0.35 M, the library over the game 0.94 M, so covering a game costs what Home does; the stage's
  frames arriving meanwhile are counted as never drawn, none imported.
- 2026-12-16: `RunningGames::paired` holds every paired openSU's game its listing names players for
  (`library::runsOnItsHost`), so a game running on a paired device leads every list here too.

2026-12-23: built and shown, here (Progress above) and for paired devices' games.
