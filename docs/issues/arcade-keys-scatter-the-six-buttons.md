---
id: 663
title: On a keyboard an arcade game's punches and kicks are scattered over the keys
status: resolved
symptom: in MAME 2010 the punches are on Z X S and the kicks on A Q W, where A S D and Z X C are expected
state_items: []
tags: [input, keyboard, libretro, arcade]
created: 2026-12-30
updated: 2026-12-30
---

# On a keyboard an arcade game's punches and kicks are scattered over the keys

Reported 2026-12-30 (a fighting game in MAME 2010, played on fedora from another device): the six attack buttons do not
stand as two rows. Expected: punches on A S D, kicks on Z X C.

Cause: `src/retro/joypad.cpp:keyIds` was one table of keys for every system, a console pad's, while a core puts an arcade
machine's buttons on whichever RetroPad buttons it likes (MAME 2010's Button 1 is A, 3 is X, 4 is Y). The letters now
follow the machine's panel (`cabinetKeys`), the one the touch layout draws: rows of three on A S D and Z X C, a single
row on Z X C V. Cores that name their buttons (FinalBurn Neo) get the same.
