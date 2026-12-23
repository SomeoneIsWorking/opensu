---
id: 431
title: Steam refusing fumarole's sign-in for a while shows as a bare failure, and openSU keeps asking
status: open
created: 2026-12-23
updated: 2026-12-23
---

# Steam refusing fumarole's sign-in for a while shows as a bare failure, and openSU keeps asking

Seen 2026-12-23 on Fedora: after about 113 sign-ins in half an hour Steam refused the account's next ones with
EResult 5 for between 20 and 100 minutes, with the stored sign-in still good (fumarole issue 17).

## Cause

- `launch/handoff.cpp:endedEarly` had only fumarole's exit status to tell, and `library/steam.cpp:Provider::listOwned`
  only logged. Nothing said that waiting helps.
- `Provider::listOwned` asked again every 2 minutes and at any listing in between, and `Provider::markUpdates`
  after it, each a refused sign-in more.

## Fix

fumarole exits with 75 when Steam refuses a sign-in it accepted before (`fumarole::signInsRefusedStatus`).

- A launch says "<game> did not start. Steam is refusing sign-ins for now. Try again later." (`LaunchSpec::refusals`),
  an install fumarole's own line, which has the same words, and Connect SteamGridDB the same instead of asking for a key.
- The library keeps its games and Steam stays ready, so no sign-in is asked for; the words show once
  (`Provider::notice`). fumarole is asked again after 30 minutes (`refusedRetryAfter`) or at the player's refresh, and
  the update check waits with it.

An older fumarole exits with 1 and is told as before.

## Left

Seen in the product: a hidden run with a stand-in fumarole that exits with 75, for the listing's words and the
launch's. The tests in `tests/library/steam_test.cpp` and `tests/launch/handoff_test.cpp` use one too.
