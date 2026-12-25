---
id: 543
title: The interface is too large on a phone at 100%
status: resolved
symptom: at Interface size 100% everything is oversized on the phone; 70% looks as 100% should
state_items: []
tags: [android, interface]
created: 2026-12-25
updated: 2026-12-25
---

# The interface is too large on a phone at 100%

Reported on 2026-12-25 on the phone (2728 x 1264, density 476, so 917 x 425 dp): 70% there looks as 100% should.

Cause: `display::DisplayScale` takes Android's density as it is. A phone held sideways is 360 to 430 dp high, while the
layouts are drawn for at least 600 (`shell_window.cpp` `minimumSize`, the smallest window on a desktop).

Fix: on an Android phone or tablet the scale is at most what gives the display's short side the layouts' 600 dp
(`display::roomyScale`): 2.11 rather than 2.98 here, 71% of the old size.

Seen on the phone on 2026-12-25 (0.7.2-935) at 100%: Home, a game's page, its menu, the Guide menu and the dialogs fit the screen with
room around them.
