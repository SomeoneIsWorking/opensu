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
