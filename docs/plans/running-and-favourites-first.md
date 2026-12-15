---
id: 309
title: Every game list puts running games first, then favourites, then the rest
status: planned
created: 2026-12-15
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
