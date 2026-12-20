---
id: 357
title: A guest that leaves while its game waits for an emulator download leaves the host refusing everyone
status: resolved
symptom: the paired device gets "fedora cannot stream <game>: a game is already running there" with no offer to close it, and the abandoned game later starts on the host by itself
state_items: []
tags: [remote-play, lan]
created: 2026-12-19
---

# A guest that leaves while its game waits for an emulator download leaves the host refusing everyone

Reported 2026-12-19 (Air streaming from fedora): asking for Vagrant Story Revamped said fedora
could not stream it because a game was already running there. A paired device is meant to be
offered closing a running game, never refused like this ([remote-busy-host](../plans/remote-busy-host.md)).

## Observed (fedora's log, 2026-12-18 21:39 UTC)

- 19.5 s: Air asks for Vagrant Story (DuckStation). DuckStation needs its update, so the launch
  waits in `PlayWait` (download from 20.2 s).
- 25.0 s: Air ends remote play; fedora says "no one plays Vagrant Story any more: closing it", and
  nothing closes: the download wait goes on.
- 30.9–35.6 s: twelve asks for Vagrant Story Revamped are refused with no game named: fedora is
  busy (`playWait_.waiting()`) and runs no game to offer closing.
- 39.8 s: the download ends and fedora starts the abandoned Vagrant Story for nobody. Only then
  does Air get the busy question, close it and play.

## Cause

`ShellApp::closeRunningGame`, `RemotePlay`'s close hook, closes only a launch that runs.
`RemotePlay` counts a guest's game as launched once `ShellApp::launch` holds it in `PlayWait`,
so when the guest leaves during the download the close finds no launch and the wait stays held.

## Fix

Closing a game here also ends a wait held for it (`ShellApp::closeGameHere` cancels `PlayWait`
for that id, and its download, and takes the launch card down); `RemotePlay`'s close hook names
the guest's game, so a guest that leaves takes its waiting game with it. `/game/close` with an id
reaches a waiting game too.

## Evidence (2026-12-19, Fedora)

A hidden openSU on its own XDG dirs with one 3DS ROM and no Azahar core: `/game/launch` starts the
core download; before the fix `/game/close` was refused (409) and the game started by itself when
the download ended. After it, `/game/close` with the game's id logs "will not start: closed while
it waited", the download stops (no core installed) and nothing launches in the next 30 s. The
remote path calls the same `closeGameHere`; it was not walked with a guest (Air is out of reach).

## Left

A wait the host's own player started (Play here, emulator downloading) still answers a paired
device with the bare refusal, since no game runs to offer closing.
