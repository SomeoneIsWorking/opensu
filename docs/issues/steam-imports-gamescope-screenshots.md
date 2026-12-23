---
id: 21
title: Steam imports Gamescope screenshots
status: resolved
created: 2026-10-21
updated: 2026-12-23
---

# Steam imports Gamescope screenshots

With openSU's Steam running (Managed or Isolated), each `gamescope_control take_screenshot` is
picked up by Steam: it moves the file into `userdata/<id>/760/remote/7/screenshots/`, adds it to
`screenshots.vdf` and deletes the original. The Isolated proof runs (2026-10-21) left twelve such
screenshots in the player's Steam library, and a run before logon created `userdata/0/760`.

The player's own screenshot of openSU would end up in Steam's library too. Find where Steam learns
of the file (Gamescope's screenshot atom or its default path) and keep openSU's tool shots out of it.

## Cause

Gamescope tells every client bound to `gamescope_control` of a screenshot asked for over Wayland:
`take_screenshot` ends in `screenshot_taken(path)` to all of them, not only to the asker
(`steamcompmgr.cpp`, `bWaylandRequested`). Steam is such a client (`steamui.so`,
`CGamescopeControllerLinux::OnScreenshotTriggered`) and takes the file at that path for its own.

## Fix

Nothing of openSU's asks that way. The Screenshot action (`app::Screenshots`) and
`tools/screenshots/shell.py` run `gamescopectl screenshot <path>`, Gamescope's console command,
which writes the file and sends no event.

Shown 2026-12-23 on the pinned fork, headless, with a client bound to `gamescope_control` standing in
for Steam: `gamescopectl screenshot` wrote its file and the client heard nothing; a second client's
`take_screenshot` reached it as `screenshot_taken` with the path.
