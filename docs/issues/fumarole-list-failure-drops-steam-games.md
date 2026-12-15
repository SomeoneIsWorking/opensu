---
id: 311
title: One failed fumarole listing drops every Steam game from the library and the LAN share
status: resolved
symptom: Fedora shared 128 games instead of 169; the log said "fumarole could not list the account's games; is it signed in?" though fumarole was signed in
state_items: []
tags: [steam, fumarole, library]
created: 2026-12-15
updated: 2026-12-15
---

# One failed fumarole listing drops every Steam game from the library and the LAN share

Seen 2026-12-15 on Fedora: at 21:43 and 22:34 `fumarole list --json` failed and openSU logged
"fumarole could not list the account's games; is it signed in?"; Fedora's library and LAN share lost
its 41 Steam games. At 22:46 the same command listed the account's games (448 licences): fumarole was
signed in throughout.

Both failures came while two openSU instances on the same home ran at once (agents' proof runs, 481535
and 538940 at 21:43), each running fumarole, which logs the account on to Steam; a second logon of
the same account most likely ends the first.

Wrong twice:
- `library/fumarole_installs.cpp` `Installs::owned` turns any failure into "is it signed in?",
  sending the player to sign in again when nothing is wrong.
- The library drops the account's games on one failed listing instead of keeping the last good list
  until a listing succeeds or the player signs out.

Expected: a failed listing keeps the last known Steam games, says what failed (fumarole's own
error), and retries; only a real sign-out empties the list. Concurrent fumarole logons from one
machine are serialised or share one session.

## Cause and fix

- Cause: `steam::Provider::list` let `Installs::owned`'s throw end the whole Steam listing, so the
  catalog showed Steam as needing attention with no games, installed ones too
  (`library::readProvider`). `Installs::owned` ran `fumarole list` with stderr discarded and blamed
  sign-in for every failure, and nothing kept two openSUs from logging fumarole on at once.
- Fix:
  - `Installs::owned` reads fumarole's stderr apart (`launch::CaptureErrors::Apart`) and throws
    fumarole's own error. It throws `SignedOut` only when `fumarole auth --status` says no account
    is kept.
  - `steam::Provider` keeps the last good owned list, this run's or the one kept at
    `<cache>/fumarole-owned.json`, across a failed listing, and asks the loader to list again
    after `ownedRetryAfter` (`Provider::listAgainIn`). A sign-out forgets the list and its file.
  - Why two logons clashed was fumarole's: every logon sent the same logon ID (its obfuscated
    private IP), and Steam ends the session whose ID a new logon repeats (EResult 34). Steam
    allows many sessions of one account. fumarole 94fe845 gives each logon its own ID
    (fumarole `docs/issues/second-logon-ends-first.md`). The per-machine logon lock openSU took
    first (1b3543db) came out again once that landed.
- Shown 2026-12-15 (Fedora, a throwaway profile with LAN off, Steam through a stand-in fumarole
  on PATH): one run listed the stand-in's two owned games and kept the list. The next run's `list`
  failed with "[fumarole:error] logon failed: LoggedInElsewhere". The log said "fumarole could not
  list the account's games: logon failed: LoggedInElsewhere; the last list is kept and asked for
  again in 120 s". The library kept its 3 games, and a search for Gravity found the Steam game, with
  Steam shown ready. Two minutes later the stand-in was asked again (`installed`, `list`) and
  answered.
- Shown 2026-12-15 with fumarole 94fe845: two `fumarole list --json` runs on Fedora 0.3 s apart
  both listed the account's 406 games; the build before it lost the second with EResult 34. With
  Fedora's sign-in copied to the ROG Ally through `auth --export` / `auth --import`, as openSU
  shares it, `list` on both devices at once both listed 406 games.
