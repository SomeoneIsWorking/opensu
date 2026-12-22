---
id: 363
title: The Steam library does not put installed games first or show which are installed
status: open
created: 2026-12-19
updated: 2026-12-22
---

# The Steam library does not put installed games first or show which are installed

Reported by the player (2026-12-19, Ally): browsing the Steam library there is no way to show only
installed games or put them first, and the tiles do not show which are installed. Wanted: installed
games first by default, uninstalled ones dimmed (grey).

## Cause

`sortGames` (`src/library/library_query.cpp`) put installed games first in Recently played only, not
in Name or Store, and `bandGames` put every favourite, installed or not, before the rest.
`HomeGrid::fillContent` never told the painter a game is not installed. Installed games only was
already in the Layout panel (Select).

## Fix

A browsed shelf puts the games not installed after the others in every sort, favourites included; a
search keeps its ranking. Installed games first in the Layout panel and Settings › Library is on by
default and turns that off (`installedFirst` in `settings.json`). `TilePainter` washes the art of a
game that is not installed with grey, under its badges. Covered by `library_query_test`,
`settings_test` and `settings_controller_test`.

Shown on Fedora on 2026-12-22 (0.7.2-494) in the GOG folder, light theme.

Left to show in the product, in the dark theme: `POST /menu/pick` `Steam > Open`, then `GET /frame.png`, with Sort by on
Name (`POST /settings` `{"sort": "name"}`): installed games first in colour, the rest greyed and
readable, in the light and the dark theme.
