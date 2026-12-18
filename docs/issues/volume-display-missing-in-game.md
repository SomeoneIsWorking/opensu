---
id: 341
title: The volume display does not show over a game on the Ally
status: open
symptom: on the Ally, changing the volume while a game is in front shows no volume display
state_items: []
tags: [overlay, volume, ally, session]
created: 2026-12-18
updated: 2026-12-18
---

# The volume display does not show over a game on the Ally

The player, 2026-12-18, on the Ally: the volume bar still does not appear in games.

The Ally's session runs 0.7.2-269-ge187dc437 (started 2026-12-17 21:11), which carries 6e447da10
("the volume display shows over a game and at either end"), so that fix does not hold on the
device. To reproduce on the Ally with a game in front, then trace where the display is lost.
