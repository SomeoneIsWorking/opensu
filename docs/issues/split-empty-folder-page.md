---
id: 567
title: Split's page of a console or folder is mostly empty
status: resolved
symptom: with a console or folder chosen in Split's list, the page beside it holds one small tile, a name and Open, and nothing else
state_items: [S005]
tags: [home, split, android]
created: 2026-12-25
updated: 2026-12-26
---

# Split's page of a console or folder is mostly empty

Reported 2026-12-25 on the phone (Split, Arcade chosen in the list): the screen looks too empty.

The page is laid out for a game, whose wide art, play time and versions fill it. A console, folder, store
or paired openSU has none of those, so its tile stands alone on a plain ground.

Wanted: the page shows what is in it. Its name, how many games and Open along the top, and under them the
covers of its games, filling the page and pressed like any other.

Built 2026-12-26: `Split` asks for what is in the focused folder (`PageAsk::folder`), `HomeShelf::inside`
lists it as opening it would, and the covers stand by `CoverWall`: a few as large as fit, many in two rows
that scroll. A press on one opens the folder with that game in focus. Right from the list goes to the
covers, Up from them to Open. A folder with no games in it keeps the plain page.

Seen in openSU run hidden, at a phone's 2728 x 1264, the Ally's 1280 x 800 and a tall 800 x 1280: a console
of 4 games, folders of 7 and 28, the scroll, and a press that opened the console on the game pressed.
