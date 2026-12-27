---
id: 587
title: Two of Wall's rail icons open the Guide menu, and its gear is a second way to Settings
status: resolved
created: 2026-12-27
updated: 2026-12-27
---

# Two of Wall's rail icons open the Guide menu, and its gear is a second way to Settings

Reported on 2026-12-27 with pictures, on a computer: in Wall the three lines at the top of the rail and the
box-like icon at its end do the same, both open the Guide menu. The gear at the foot looks redundant too,
the Guide menu having Settings.

Expected: each icon of the rail has one purpose of its own, the three lines being the way to the Guide
menu, and says its name.

The box is Stores, and the pad above it Consoles: each was to open the list of its places (plan 564).

Cause: `src/app/shell_app.cpp:pressHome` opened the Guide menu and then asked it for the list. The press comes from
inside the navigator, which puts the menu up only once the press is done, so `GuideMenuController::openGroup` found no
menu open and did nothing. The plain Guide menu was left.

Fix: such a press has a kind of its own (`HomeStyle::Press::Kind::Group`) and opens the list by itself; Back, Escape or
a press beside it leads to Home, a place chosen goes there. The Guide menu's own Consoles and Stores are as they were.
They stand in the rail only with something in them.

The gear is gone from the rail. Settings is in the Guide menu by its name, always the last before Power. With a mouse
or a finger that is two presses for one; with a pad or keys nothing changes, the rail never was in their way.

The icon under the mouse shows its name. On an Android TV, Back in a list of the Guide menu no longer leaves openSU as
well as the list.

The other bars: Showcase's sections, with Back, Search and the lines for a finger, and the line over Wall's covers on a
narrow window lead to one place each; `showcase_test` and `wall_test` compare them. Split has the place's name alone
for the menu.
