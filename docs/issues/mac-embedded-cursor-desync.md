---
id: 274
title: Maximizing openSU on the Mac puts an embedded game's cursor apart from the Mac's
status: open
created: 2026-12-09
updated: 2026-12-09
---

# Maximizing openSU on the Mac puts an embedded game's cursor apart from the Mac's

The player, 2026-12-09 (MacBook Air, Zuma's Revenge embedded in openSU on runner -7): "if I
maximize openSU then game's cursor and PC cursor get desynced".

Owner: `src/app/game_overlay_layer_host.mm`, which fits the game's main window into openSU's window
(letterboxed) and sends it the mouse over it. Not yet reproduced or traced.

The player, 2026-12-09 (MacBook Air): the game's cursor also judders.

Read on HEAD, not yet proven: while the game hides its cursor, the layer host sends each move twice,
an absolute position (`embed_.mouse`, in the window's pixels) and a relative motion
(`embed_.relative`, in Mac points, not divided by the window's scale). A game that reads both would
see its cursor jump past and snap back on each move (the judder), and drift once maximizing makes
the scale differ from 1 (the desync). Needs the Mac's [embed] log and the corners test from mac-rc.
