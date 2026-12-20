---
id: 283
title: Focus in the file chooser climbs on its own
status: resolved
created: 2026-12-19
updated: 2026-12-19
---

# Focus in the file chooser climbs on its own

Status: fixed.

Reported 2026-12-19 on the Mac (openSU 0.7.2-27-g4bc51c2a5-dirty): in Add a game's file chooser the focus kept moving up
by itself, then stopped; the user doesn't know what sets it off.

Seen live the same day through the control channel while it happened: with no injected input
(`[control] injected` lines only for the probe's own moves, nothing else on port 7311), focus
stepped up one row every 0.1 to 0.5 s and wrapped from the top entry to the last file, each step
with `inputDevice` keyboard (keyboard and mouse) and `pointing` true. With the chooser closed,
Library's focus stayed put.

The user then found the trigger: reaching a text field (the chooser's Path field) with the arrow
keys. Sampled again while it ran: focus stepped up about every 0.1 s with macOS reporting no arrow
key held (`CGEventSourceKeyState`).

Cause: `ShellApp::handleKeyboard` (src/app/shell_app.cpp) returned before
`ShortcutRouter::fromKeys` whenever a field took the keys (typing, or a paste). Up landing on the
Path field starts typing, so Up's release arrived in a typing frame and was dropped; the router
kept Up held and the navigator repeated it, walking focus up the list (and off the field, which
starts it again).

Fix: the router reads every frame's keys; while a field or a paste takes them, only the releases
go on to the shell.

Checked 2026-12-19 on the Mac: the user moved Up onto the Path field and back down into the list on
the fixed build, and focus stayed put.
