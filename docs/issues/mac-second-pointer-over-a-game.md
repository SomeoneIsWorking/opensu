---
id: 664
title: A game that draws its own cursor shows the Mac's pointer as well
status: open
symptom: Slay the Spire on the Mac shows two pointers, its own and macOS's
state_items: [S066]
tags: [wine, mac, embed, mouse]
created: 2026-12-30
updated: 2026-12-30
---

# A game that draws its own cursor shows the Mac's pointer as well

Reported 2026-12-30 on the Mac, in Slay the Spire: its own cursor and macOS's pointer show together.

Cause: the game gives Windows a 16x16 cursor with nothing in it, which winemac did not report as hidden. From Wine f275519 it does.
openSU also took the cursor messages of Wine's own explorer.exe for the game's; it follows the process in front now.

Open until it has been seen in play.
