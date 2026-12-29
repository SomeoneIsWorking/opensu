---
id: 610
title: Each of the player's folders is an entry of the main menu
status: resolved
symptom: Local Co-Op stands in the main menu beside Home, Library, Favourites and Stores
state_items: [S067]
tags: [home, folders]
created: 2026-12-29
updated: 2026-12-29
---

# Each of the player's folders is an entry of the main menu

Reported 2026-12-29 with a screenshot: Local Co-Op does not belong in the menu by itself; it is a folder and should be with
the folders.

Cause: the menu lists every top-level folder of the player's as a place of its own (`homePlaces`, `src/ui/home_places.cpp`),
as [564](../plans/one-left-menu.md) laid out, while consoles and stores stand behind one entry each.

Fix: the player's folders stand behind one Folders entry, with the same games in them. A folder the player shows as a tab
keeps its own place, as Favourites does.
