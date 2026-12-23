---
id: 438
title: Steam Workshop from a game's page
status: in-progress
created: 2026-12-23
---

# Steam Workshop from a game's page

Asked by the user 2026-12-23 for games that come through fumarole, whose plan 19 fetches the items and shows them to the
game.

A Steam game that has a Workshop gets a Workshop row on its page: the items subscribed to with their state, and the
game's Workshop to browse and search with pictures, each item with Subscribe or Unsubscribe. Downloads show in
Downloads; items are brought up to date before the game starts. With the Steam client as the source of games, Steam
does this itself and the row is not shown.

## How a Workshop is known

No sign-in is spent on it. Steam's public store call that already gives a game's tags (`steam_facts`) also lists its
features; feature 30 is the Workshop. A game Steam does not mark so (Hello Neighbor) but that has items here has
fumarole's own record, `workshop/<app>/items.vdf` in its data folder, which is only looked for.

## How it works

- `workshop_service` holds the one `fumarole workshop session` process, started when the page opens and told to stop
  when it closes, or once its downloads are through. The process signs in once; every list, search, page and Subscribe
  goes over it. Its contract is fumarole's `docs/workshop.md`.
- Downloads are rows of Downloads (`workshop:<app>`) with Cancel, on the page and after it closed.
- A game with subscribed items gets them brought up to date before it starts, with the progress on the launch card and
  the card's Cancel. `fumarole workshop installed` answers first, with no sign-in, so a game without items is not held up.
  A sync that succeeded in the last 20 minutes is not repeated. A failed one is said in a toast and the game starts.
- Preview pictures come from Steam's picture host, which needs no sign-in, through `artwork::WebPictures`.

- Cancel reads as stopped at once; fumarole ends the pieces on their way in the background.

## Shown

Hidden runs on Fedora, 2026-12-23. With a stand-in fumarole on real public items, in Grid, Wall and Split: the row, both
tabs, order, tag, words typed on the on-screen keyboard, pages, an item's page, Subscribe, the row in Downloads, items
downloaded before a start with their progress on the launch card and the game started after them, and Steam refusing
sign-ins. With fumarole and Steam on Hello Neighbor, in Showcase: its 2 subscribed items, 3023 to browse, the second page
while an item downloaded, an item of 221 MB subscribed, downloaded and unsubscribed, and one of 596 MB cancelled in
Downloads and unsubscribed. The page took one sign-in.

Still to show: a start through fumarole itself that updates items first, and an item updated by its author.
