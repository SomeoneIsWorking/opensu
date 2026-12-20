---
id: 382
title: Refresh library does not ask fumarole for newly purchased Steam games
status: open
created: 2026-12-20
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

Fix at the owner: a refresh the player asks for makes the Steam provider ask fumarole for the
owned games again; the other relistings, such as a folder change, keep the cached list.
