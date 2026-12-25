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

Fix: the keyboard button of the left swipe (546) opens openSU's own touch keyboard over the game (plan 555), which types
into it. A touch that leaves the game's text cursor showing opens it as well, where the game sets that cursor. The game
is neither moved nor resized. Letters no key types go to the game as Unicode input.

On 2026-12-25 the user settled what is needed: the keyboard button from the left swipe is enough, and opening by itself
in a text box is a bonus. The automatic part stays while it does no harm; games it misses are not a defect.

Seen on the phone on 2026-12-25 (0.7.2-935): the keyboard button opens the system keyboard and its keys type into Zuma's Revenge's name
box. A touch in the box does not open it by itself there. That keyboard was
replaced by plan 555's, seen in the same name box on 2026-12-26.
