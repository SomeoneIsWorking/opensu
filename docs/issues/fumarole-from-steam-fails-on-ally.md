---
id: 107
title: "Use this PC's Steam login" does not sign fumarole in
status: resolved
created: 2026-11-27
updated: 2026-12-01
---

# "Use this PC's Steam login" does not sign fumarole in


Reported by the player (2026-11-27, Ally, e040b6d1): the Use this PC's Steam login option does not work here and
needs fixing.

Cause: the Ally's Steam remembers two accounts, neither marked `MostRecent`, and only one has a
saved token. fumarole's `steam_login.cpp:most_recent_account` refused any choice among several
accounts. Fixed in fumarole 5241e3e: it picks among the accounts with a token. Shown on the Ally
2026-11-27: Painted Wall's "Use this PC's Steam login" signed in, Steam's tile came back, and
`fumarole list` returns the account's 406 games.
