---
id: 283
title: Focus in the file chooser climbs on its own
status: open
created: 2026-12-19
updated: 2026-12-19
---

# Focus in the file chooser climbs on its own

Status: open, not reproduced on demand.

Reported 2026-12-19 on the Mac (openSU 0.7.2-27-g4bc51c2a5-dirty): in Add a game's file chooser the focus kept moving up
by itself, then stopped; the user doesn't know what sets it off.

Seen live the same day through the control channel while it happened: with no injected input
(`[control] injected` lines only for the probe's own moves, nothing else on port 7311), focus
stepped up one row every 0.1 to 0.5 s and wrapped from the top entry to the last file, each step
with `inputDevice` keyboard (keyboard and mouse) and `pointing` true. With the chooser closed,
Library's focus stayed put.

Candidates, neither confirmed: a key held down whose release openSU never got (repeat Up), or wheel
events with the pointer resting over the list (`Navigator::pointer` scrolls the list and sets
`focusFromPointer`, so focus follows the rows passing under the pointer). Next time it happens,
log the SDL key and wheel events reaching `ShellWindow` for a few seconds to tell them apart.
