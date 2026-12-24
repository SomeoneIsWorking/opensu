---
id: 523
title: A fumarole older than openSU is only complained about, with no way to update it
status: investigating
symptom: a red notice says "The fumarole here is too old to list Steam's games. Update it." and nothing in openSU updates it
state_items: []
tags: [steam, fumarole, mac, install]
created: 2026-12-24
updated: 2026-12-24
---

# A fumarole older than openSU is only complained about, with no way to update it

Seen by the user on the Mac on 2026-12-24, who asked what the notice is and why it is there at all.

openSU reads the account's Steam games with `fumarole library`, one sign-in for everything. `fumarole` is a program of its
own beside openSU, so an update of openSU alone can leave one that does not know that command yet: it exits with 2 and
`library/fumarole_installs.cpp:Installs::library` throws `TooOld`. The Mac's openSU was updated for its tests and its
fumarole was not.

Cause behind it: nothing installs or updates fumarole for the player. It has no releases, openSU looks for it on `PATH`,
and the notice asks for something the player has no button for.

To do:
- fumarole releases for Linux, macOS and Windows, which openSU downloads by revision and checks, as it does runners.
- Adding Steam through fumarole fetches it when it is missing; an openSU that needs a newer one updates it in the background
  before it asks for the games, and the notice goes away. A fumarole the player built stays theirs: openSU leaves one it did
  not install alone, and only then says what is wrong.
- Until then an agent that updates openSU on a machine updates its fumarole in the same go.
