---
id: 544
title: The game menu's last row lies outside its card on the phone, and a scrolled list's shadow is cut off
status: resolved
symptom: Uninstall is drawn below the menu's card; the shadow under the Guide menu's last group ends in a hard edge
state_items: []
tags: [android, interface]
created: 2026-12-25
updated: 2026-12-25
---

# The game menu's last row lies outside its card on the phone

Reported on 2026-12-25 on the phone, two pictures. The game menu's rows are a plain column, which overflows a card kept
to the screen's height. The Guide menu scrolls, and gpu2d's `ScrollView` clips at its own frame, where the last group's
shadow still has room to fall.

Fix: the game menu's and the Guide lists' rows scroll in their card, and gpu2d's `ScrollView` widens its clip by the
shadow's reach at an end of the content that is in view (gpu2d 13a59c4).

On 2026-12-25 openSU's pinned gpu2d (`tools/check/pins.py`) was still the revision before that, so the packages were built
without the shadow's half: at the phone's size in a hidden run the game menu's rows scrolled in their card and the Guide
menu's shadow was still cut off. The pin is 13a59c4 now, and the same run shows the shadow whole.

Seen on the phone on 2026-12-25 (0.7.2-935): the game menu's Uninstall row is inside its card, and the Guide menu's last row has its
shadow whole.
