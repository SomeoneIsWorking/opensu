---
id: 678
title: A game's own banner and logo do not reach a paired openSU
status: resolved
symptom: on the Mac, a game of the player's own on the Fedora PC shows its cover, and behind it the blurred cover instead of its banner
state_items: []
tags: [lan, artwork]
created: 2026-12-31
updated: 2026-12-31
---

# A game's own banner and logo do not reach a paired openSU

Reported 2026-12-31 from the Mac. The game's menu entry on the PC names a cover, a wide picture and a logo of its own, and is in no store.

Cause: `GET /lan/library` carries one token, for the cover. The other openSU looks a wide picture and a logo up itself, which only finds games
SteamGridDB knows.

Fix: the listing also carries tokens for the wide picture and logo of a game that brings its own cover (`lan::SharedLibrary::share`); the guest
fetches and keeps them as it does the cover. Both openSUs need the new version. `tests/lan/lan_node_test.cpp` shows a banner and a logo arriving.
Not seen on the Mac yet.
