---
id: 274
title: Maximizing openSU on the Mac puts an embedded game's cursor apart from the Mac's
status: wontfix
created: 2026-12-09
updated: 2026-12-10
---

# Maximizing openSU on the Mac puts an embedded game's cursor apart from the Mac's

The player, 2026-12-09 (MacBook Air, Zuma's Revenge embedded in openSU on runner -7): with openSU
maximised, the game's cursor and the system's cursor drift apart.

Owner: `src/app/game_overlay_layer_host.mm`, which fits the game's main window into openSU's window
(letterboxed) and sends it the mouse over it. Not yet reproduced or traced.

The player, 2026-12-09 (MacBook Air): the game's cursor also judders.

Read on HEAD, not yet proven: while the game hides its cursor, the layer host sends each move twice,
an absolute position (`embed_.mouse`, in the window's pixels) and a relative motion
(`embed_.relative`, in Mac points, not divided by the window's scale). A game that reads both would
see its cursor jump past and snap back on each move (the judder), and drift once maximizing makes
the scale differ from 1 (the desync). Needs the Mac's [embed] log and the corners test from mac-rc.

## Cause (2026-12-09, read in openSU 2a8ddbb6 and winemac 4e51660 by mac-rc, checked here)

Each move is applied twice. `game_overlay_layer_host.mm` sends `mouse` (window pixels) and, while
the game hides its cursor, `relative` (Mac points, not divided by the window's scale). winemac's
embed handler (`cocoa_window.m`) posts `mouse` as MOUSE_MOVED_ABSOLUTE only when it floors to a
pixel other than `embed_cursor`, and `relative` as MOUSE_MOVED_RELATIVE truncated to whole points
without updating `embed_cursor`. The relative step overshoots and the next absolute snaps back
(judder, at any scale); scaled up, small moves floor to the same pixel, the absolute is dropped and
the relative steps add up (drift).

Fix, split by owner: openSU sends `relative` in the game window's points (divided by the scale);
winemac applies one of the two per move, `relative` only while Wine has the cursor captured, and
keeps `embed_cursor` in step (contract in docs/plans/mac-wine-embed.md). Not yet built or run on
the Mac.

2026-12-09, runner-mac through mac-rc: the winemac half is in Wine 03e3fa1, released as
`GE-Proton11-12-macos-8`. `relative` applies only while the game captures the cursor (a ClipCursor
smaller than the screen, or a hidden cursor moved with SetCursorPos), else `mouse`; an applied
relative moves `embed_cursor`, clamped to the clip, and keeps the fraction. Zuma uses neither, so it
gets `mouse` only. Its test client (tests/embed/client.py --cursor, tests/embed_input.c) lands all
7 clicks on -8, where -7 missed the 3 captured ones. Open until the player sees the cursor follow
in openSU with 8fab8ecf and -8.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
