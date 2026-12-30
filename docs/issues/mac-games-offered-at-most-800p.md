---
id: 659
title: A Windows game on the Mac is offered no resolution above 800p
status: open
symptom: Resident Evil 5's settings stop at 1280x800 on the Mac
state_items: [S066]
tags: [wine, mac, embed, resolution]
created: 2026-12-30
updated: 2026-12-30
---

# A Windows game on the Mac is offered no resolution above 800p

Reported 2026-12-30 on the Mac, in Resident Evil 5: its resolution can't be set higher than 800p.

Cause: `embed_update_display_devices` in winemac offered sizes up to openSU's screen in points (1280x832), not in pixels. From Wine
f275519 the list goes up to the pixels, 2560x1664 on this display, with the 16:10 sizes. The desktop's own size stays in points, so a game
that caps itself at the desktop's size, as Slay the Spire does, goes up to 1280x832, which fills the window.

Open until it has been seen in play.
