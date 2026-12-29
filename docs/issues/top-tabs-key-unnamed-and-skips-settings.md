---
id: 631
title: The key that steps through the top tabs is named nowhere and never reaches Settings
status: open
symptom: in Tiles, R goes Home, Library, Favourites and round again, past Settings, and no prompt mentions R
state_items: [S067]
tags: [ui, home, tiles, prompts]
created: 2026-12-29
updated: 2026-12-29
---

# The key that steps through the top tabs is named nowhere and never reaches Settings

Reported 2026-12-29 on the Mac with a picture of the bar at the top of Tiles: Home, Library, Favourites, Settings. The user found
by chance that R moves along it. Nothing on the screen says so, and it covers only the first three.

What the code has (`4b670a3ed`): `HomeScreen` (`src/app/home_screen.cpp`) answers PreviousTab and NextTab with `hooks_.turn`, in
styles with bars only. Downloads, Settings, Workshop and Quick settings name the pair in their prompts ("Tab", "Category"); Home doesn't.
`docs/guide/controls.md` lists LB / RB, `[` / `]` and "R for next" as "Previous / next section: Home, Library", so R has no partner key
for going back, and the row leaves out Favourites.

Wanted: the prompts or the bar itself say which button steps through the tabs, for the device in use, and the step covers every entry the
bar shows, Settings included. Settings is a screen of its own with the same buttons for its categories, so going back out of it needs
settling with the fix.
