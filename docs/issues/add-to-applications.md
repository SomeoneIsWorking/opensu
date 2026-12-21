---
id: 399
title: Add to Applications, starting a game with or without openSU
status: resolved
created: 2026-12-22
updated: 2026-12-22
---

# Add to Applications, starting a game with or without openSU

Status: resolved.

Asked 2026-12-22 on the Mac, after installing two Steam games through openSU (fumarole): the games
should start on their own, without openSU, by something like an Add to Applications action that then
asks whether the entry opens the game inside openSU or standalone. The player wants standalone for
these; Bloons TD 6 is the one to test with.

## Design

- More on an installed game's details page has Add to Applications (macOS only). It asks: on its
  own, without openSU, or in openSU. Once added the row reads In Applications with how it starts,
  and the same question changes or removes it. Uninstalling the game in openSU removes the entry.
- An entry is a small `.app` in `~/Applications` with the game's name and icon
  (`library::MacAppEntries`). Its Info.plist names the game and how it starts, so no other record is
  kept; an app openSU did not write is never replaced.
- On its own runs the game's launch command (`fumarole launch 960090 --os macos`), so Steam Cloud
  still syncs. A start that fails within 20 seconds shows an alert with the reason. It is offered
  only where openSU sets nothing up (`startsStandalone`): not for ROMs, Windows builds, games
  through the Steam client or games on another openSU.
- In openSU uses `--play ID`: the openSU that runs takes the game, else one is started with it.

## Shown on the Mac, 2026-12-22

- Hidden run: the row, the question and the written entry for Bloons TD 6. That entry, opened with
  no openSU running, started the game as a foreground app in its own Dock icon; ended, fumarole
  finished with it.
- An unknown app id reached the alert with fumarole's reason (its text recorded by a stand-in for
  `osascript`).
- Hidden run with `--play steam:1` said the game is not in the library; `/game/play steam:960090`
  then started Bloons TD 6 to its window.
- The installed build: both games added on their own from the details page; each entry started its
  game with openSU closed. Bloons TD 6 added in openSU started in the openSU that ran, and with none
  running started one that played it.
- Removing the entry on an uninstall is not shown in the product; no installed game was uninstalled
  for it.
