---
id: 596
title: Donkey Kong Country Returns HD ends at once over remote play
status: open
symptom: Returns HD started from the Ally, hosted on Fedora, is gone about a second after it starts
created: 2026-12-27
updated: 2026-12-27
---

# Donkey Kong Country Returns HD ends at once over remote play

Reported by the player 2026-12-27: Returns HD crashed.

Fedora's journal has two starts from the Ally that day. At 15:00:50 the Country-Box copy (`own:29`) started; at
15:00:51.880 the guest left ("the player ended remote play") and the host closed the game. At 15:02:47 the ROM copy
started in Eden, showed its window at 15:02:49, and the guest left at 15:02:55 with the same reason. No core dump of
either game on Fedora.

Cause: not known. Whether the player, or the Ally's openSU by itself, ended the first session is open.
