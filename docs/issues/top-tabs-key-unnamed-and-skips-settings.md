---
id: 631
title: The key that steps through the top tabs is named nowhere and never reaches Settings
status: investigating
symptom: in Tiles, R goes Home, Library, Favourites and round again, past Settings, and no prompt mentions R
state_items: [S067]
tags: [ui, home, tiles, prompts]
created: 2026-12-29
updated: 2026-12-30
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

Cause: `ShellApp::cycleSection` cycles `ShelfBrowser`'s tabs, which hold no Settings, while `showcaseSections` adds Settings to the bar on its
own; and `Showcase::paintSections` never drew the glyphs that the iiSU dock (`DockPainter`) has at its ends. On the keyboard R was a second
key for next alone.

Fix:

- Showcase draws LB and RB at the ends of its tabs, as the device in use names them, and none while a mouse, a finger or a TV remote leads.
- A step past the last tab or before the first opens Settings (`ShellApp::stepSection`, `HomeStyle::settingsAmongTabs`). LB and RB then go
  through its categories as before; LB on the first closes Settings on the last tab, and RB on the last goes on to Home. B leaves as ever.
  Settings opened from the Guide menu keeps stopping at its ends. Wall and Split show no Settings with their places, so their step is
  unchanged.
- Q and R are the keyboard's pair and what the prompts name, since the bracket keys print other signs on many layouts; `[` and `]` still work.
  A key the player gave another action stays with that action.

To look at: Showcase's top bar with a pad and with the keyboard, on a wide and a narrow window, and RB from Favourites into Settings and LB back.

Seen on the Mac 2026-12-30 (38a16f084, hidden run, 1280x800 and 520x900): the bar shows LB and RB at its ends, and Q and R after a key was
pressed. RB goes Home, Library, Favourites, Settings, and LB from Settings' first category goes back to Favourites; R and Q do the same.
On the narrow window Q from Home opens Settings. The buttons there came from the control channel, not from a real pad.
