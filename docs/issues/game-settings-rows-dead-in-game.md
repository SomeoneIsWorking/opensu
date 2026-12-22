---
id: 419
title: Button mapping does not open from Game settings over a running game
status: resolved
symptom: Guide, Game settings, Controls, Button mapping; A does nothing
state_items: []
tags: [guide, mapping, settings]
created: 2026-12-22
updated: 2026-12-22
---

# Button mapping does not open from Game settings over a running game

Reported 2026-12-22 (the Ally, openSU 0.7.2-406, Hello Neighbor running): the row takes the focus and A does
nothing.

Cause: `src/app/details_controller.cpp:rowGame` looked the running game up with `ShellApp::shownGame`, which
only searches the tiles on the grid. With Library at its folders behind the game, the game has no tile, so the
press was dropped. The rows under Compatibility had the same fault.

Fix: the panel's rows look their game up in the library (`DetailsController::Hooks::owned`). The details page
still goes by the grid, since it closes with its tile. `details_page_flow_test` covers it.

Shown 2026-12-22 on Fedora (0.7.2-549, hidden, a small own game running, Library at its folders): A on Button
mapping opens the mapping board over the game.
