---
id: 311
title: One failed fumarole listing drops every Steam game from the library and the LAN share
status: open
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
