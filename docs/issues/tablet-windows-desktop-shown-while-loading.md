---
id: 528
title: A Windows game on the tablet shows a bare desktop while it loads
status: resolved
symptom: after Play on Hades, 20 s of an empty blue Windows desktop with a Start button
state_items: [S077]
tags: [android, wine, ui]
created: 2026-12-24
updated: 2026-12-24
---

# A Windows game on the tablet shows a bare desktop while it loads

Seen at Hades' first start from openSU on the MatePad, 2026-12-24.

Cause: `WindowsGameActivity`'s loading page was the activity's content only until Wine made its desktop, which is long
before the game has a window (the prefix, fumarole's launcher and the game's own start come between).

Fix: the page stays over the desktop until a window that is not the desktop, its taskbar or a child of another shows.

The first form of the fix (db0671441) ended every Windows game at its start: the page was detached from a parent that
`setContentView` had already taken it from. The page is now only added over the desktop.

Seen on the MatePad on 2026-12-25 (0.7.2-898): Zuma's Revenge shows the loading page until its own window comes.

Since plan 556 the page stays until a program has drawn a picture, and the desktop is never drawn (Wine for Android 11.22-6).
