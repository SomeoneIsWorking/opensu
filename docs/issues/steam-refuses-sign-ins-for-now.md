---
id: 431
title: Steam refusing fumarole's sign-in for a while shows as a bare failure, and openSU keeps asking
status: resolved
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

fumarole exits with 75 when Steam refuses, for now, a sign-in it accepted before, and with 77 when the sign-in ran out
or was refused for 24 hours (`fumarole::signInsRefusedStatus`, `signInEndedStatus`).

- A launch says "<game> did not start. Steam is refusing sign-ins for now. Try again later.", or to sign in again
  (`LaunchSpec::refusals`). An install shows fumarole's own line, which has the same words, and Connect SteamGridDB says it
  instead of asking for a key.
- The library keeps its games and Steam stays ready; the words show once (`Provider::notice`). On 77 Library › Add offers
  "Sign in to Steam" (`SourceStatus::signInAgain`), and a sign-in made there asks fumarole at once.
- fumarole is asked again after 30 minutes (`refusedRetryAfter`) or at the player's refresh, and the update check waits with
  it.
- The owned games and the update check come from one `fumarole library --json`, so openSU's start is one sign-in, not two.
- An error's toast has its own text colour, `onToastError`: the dark themes drew it in the dark ink of their pale toasts.
- A game whose Wine does not come up says so, where the words named the prefix's folder (`launch/shared_sessions.cpp`).

openSU has no fumarole pin and runs the one on PATH. One from before `library` exits with 2: openSU says "The fumarole here
is too old to list Steam's games. Update it.", keeps the last list and the installed games, which still start, and asks
again every 2 minutes, with no sign-in. There is no second way to ask, so fumarole is updated before openSU.

## Seen

2026-12-23, a hidden run with a stand-in fumarole for each status: 75 says "Steam is refusing sign-ins for now. Try
again later." as the library lists, which keeps its 407 Steam games; 77 says the sign-in has ended, Add offers "Sign in to
Steam", and a game that does not start names Library › Add; 2 keeps the last list. `fumarole library --json` against Steam
itself gave 407 games and 57 updates in one sign-in.

A launch that finds the sign-in ended names Library › Add, whose row comes with the next listing that asks Steam: up to 30
minutes later, or at once when the player refreshes the library.
