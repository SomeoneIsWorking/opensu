---
id: 641
title: Play downloads Workshop mods before a launch that doesn't use them, and doesn't ask how to launch
status: investigating
symptom: Slay the Spire's Play shows "Downloading The Packmaster…" though the player picked the launch without mods earlier, and no question came this time
state_items: []
tags: [launch, workshop, fumarole]
created: 2026-12-29
updated: 2026-12-30
---

# Play downloads Workshop mods before a launch that doesn't use them, and doesn't ask how to launch

Reported 2026-12-29 on the Mac with a picture of the launch card: it downloads a Workshop mod before the game starts. The player had
picked the launch without mods the first time, and this time wasn't asked how to launch.

The first launch, picked without mods, didn't download anything. The later one, on the same install, asked nothing and downloaded.

A launch without mods shouldn't wait for them. The mods can be fetched when the launch with mods is picked, or behind the player's back.
If the first answer is remembered, the page has to show which way Play launches and let the player change it.

## Cause

`WorkshopLaunch::begin` brought the subscribed items up to date before every start, and which way to start was asked only later, inside
the launch. So the mods downloaded before the question. No answer was kept anywhere: the question came at every start, after the
download. The first launch most likely had no Workshop record yet, so nothing downloaded then.

## What Steam does

Asked by the user 2026-12-29: do the same as Steam, no guessing from a way's name. Read in the client's own files and logs on Fedora:

- Subscriptions are checked when the client starts and then once a day for each game, and items download in the background.
- A game's start checks its list while the process is created, and doesn't hold the start for it. The client has a launch step for
  Workshop downloads; none of the 114 starts in the logs showed it, so when it holds a start isn't seen.
- The dialog that asks for a launch option has "Always use this option", and the game's properties have the same choice with "Ask when
  starting game". Steam knows nothing about which option uses mods.

## Fix

Built 2026-12-29, its tests pass; in a hidden run the question, Always use this option and Starts by were seen. Not yet tried by the user.

- `workshop_refresh` keeps items current in the background: once a day and after the game was played, never while a game runs. The check
  at a start moved to after the game, as the items could otherwise change under it.
- A start checks nothing. It waits only for that game's items already coming down, whichever way was picked.
- `route_ask` asks which way first, with Always use this option. Starts by on the game's settings shows the way kept and changes it.

To see on the Mac: Slay the Spire asks at once and starts with no download; with Always use this option it stops asking, and its settings
show the way kept.

Seen on the Mac 2026-12-30 (38a16f084, hidden run): Play asks "How should it start?" within two seconds, and Play there starts the game with
nothing downloaded. With Always use this option the next Play starts without the question, and Compatibility shows Starts by: Play. With Mods was
not started.
