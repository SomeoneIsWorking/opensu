---
id: 382
title: Refresh library does not ask fumarole for newly purchased Steam games
status: resolved
created: 2026-12-20
updated: 2026-12-23
---

# Refresh library does not ask fumarole for newly purchased Steam games

Reported 2026-12-20 (Fedora host, streaming to the Ally): the user wanted to know how to make
games bought since openSU started show up in the library.

Expected: Refresh library, from the Steam entry's context menu, lists every game the account owns,
purchases made since start-up included.

Observed: the refresh re-reads the installed games only. Owned but uninstalled games come from
fumarole, which `library::steam::Provider::list` (`src/library/steam.cpp`) asks just once per
run, and asks again only after a failure (`!owned_ || ownedStale_`). A new purchase appears only
once openSU restarts.

Cause: `library::steam::Provider::list` could not tell the player's refresh from any other
relisting, so it kept its cached list for both.

## Fix

`CatalogLoader::refreshAnew`, which the tile menu's and the layout panel's Refresh library call
(`ShellApp::refreshLibrary`), tells each provider to ask its store anew (`Provider::askAnew`); the
Steam provider then asks fumarole for the owned games and the update check again. The other
relistings keep the cached list. `fumarole list` signs in and reads the licence list on every call.
Covered by `steam_test` and `catalog_loader_test`.

Shown 2026-12-23 in a hidden run on Fedora, 0.7.2-619, with a stand-in fumarole whose account gains a game
after the start: `POST /menu/pick` `Steam > Refresh library` asks it for the owned games again and the new one
is on the shelf (95 games, then 96).
