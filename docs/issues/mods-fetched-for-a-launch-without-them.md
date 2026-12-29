---
id: 641
title: Play downloads Workshop mods before a launch that doesn't use them, and doesn't ask how to launch
status: investigating
symptom: Slay the Spire's Play shows "Downloading The Packmaster…" though the player picked the launch without mods earlier, and no question came this time
state_items: []
tags: [launch, workshop, fumarole]
created: 2026-12-29
updated: 2026-12-29
---

# Play downloads Workshop mods before a launch that doesn't use them, and doesn't ask how to launch

Reported 2026-12-29 on the Mac with a picture of the launch card: it downloads a Workshop mod before the game starts. The player had
picked the launch without mods the first time, and this time wasn't asked how to launch.

The first launch, picked without mods, didn't download anything. The later one, on the same install, asked nothing and downloaded.

A launch without mods shouldn't wait for them. The mods can be fetched when the launch with mods is picked, or behind the player's back.
If the first answer is remembered, the page has to show which way Play launches and let the player change it.

## Cause

`WorkshopLaunch::begin` brought the subscribed items up to date before the game's launch began, and which way to start is asked only
inside the launch (`GameLaunch::pickRoute`). So the mods downloaded before the question. No answer is remembered anywhere: the question
comes at every start, after the download. The first launch most likely had no Workshop record yet, so nothing downloaded then.

## Fix

Written on `next`, not built or tested yet. A held game with several ways to start asks first (`route_question.*`), and the launch goes on
with the answer without asking twice. Steam's data doesn't say which way plays mods, so the way's name decides: where one is
named for mods ("Play With Mods"), only that one waits for them; where none is, every way waits as before.

To see on the Mac: Slay the Spire asks at once, and without mods starts with no download.
