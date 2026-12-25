---
id: 545
title: No keyboard opens for a Windows game's text box on Android
status: investigating
symptom: Zuma's Revenge asks for a name on the phone and tapping the box brings up no keyboard
state_items: []
tags: [android, wine, input]
created: 2026-12-25
updated: 2026-12-25
---

Reported on the phone (HONOR 600) on 2026-12-25: Zuma's Revenge asks for the player's name, and the
on-screen keyboard does not come up although it is a text box.

Wine's Android window takes key events but has no input connection, and nothing asks Android for its
keyboard.

Fix: Wine's activity opens the system's keyboard for a touch that leaves the text cursor showing
(`ScreenKeyboard` in `dlls/wineandroid.drv/WineActivity.java`), closes it for a touch elsewhere, and fits
the whole game above the keyboard (moving the picture up by the last touch pushed the box off the top, seen on the phone). The text cursor is the only sign of a
field that a program drawing its own controls gives Windows; Zuma's Revenge sets it unless its own drawn
cursors are on. For programs that never set it, the swipe from the left edge brings a keyboard button (546).
Letters no key types go to the game as Unicode input, which needs Wine for Android 11.22-5.

On 2026-12-25 the user settled what is needed: the keyboard button from the left swipe is enough, and opening by itself
in a text box is a bonus. The automatic part stays while it does no harm; games it misses are not a defect.

Seen on the phone on 2026-12-25 (0.7.2-935): the keyboard button opens the system keyboard and its keys type into Zuma's Revenge's name
box. A touch in the box does not open it by itself there. Letters no key types are still to be tried. The keyboard is
replaced by plan 555, on the one screen of plan 556.
