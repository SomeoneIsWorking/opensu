---
id: 666
title: Windows games on the Mac take long to start and leave a black screen after they end
status: open
symptom: a Windows game takes a long time to appear, and after it exits openSU stays black for a while
state_items: [S066]
tags: [wine, mac, embed, launch]
created: 2026-12-30
updated: 2026-12-30
---

# Windows games on the Mac take long to start and leave a black screen after they end

Reported 2026-12-30 on the Mac: starting a game takes long, and after it exits the screen stays black for a bit.

Measured in a hidden run, Slay the Spire: 9 s from Play to its window with the prefix set up; the first start after a change of Wine
takes 12 to 22 s more to update the prefix. The start reported took 40 s while other hidden test games ran on the same Mac. After the game
closed, 1.6 s passed, nearly all of it the cloud sync, before openSU came back.
