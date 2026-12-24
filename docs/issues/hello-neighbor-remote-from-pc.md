---
id: 485
title: Hello Neighbor with Toy Box played on the Ally from the Fedora PC
status: investigating
symptom: the game with its Toy Box mod should be playable on the Ally by remote play from the PC, with the progress made so far
state_items: []
tags: [remote-play, hello-neighbor, saves]
created: 2026-12-23
updated: 2026-12-24
---

Asked by the user on 2026-12-23 (through the Fedora coordinator): the PC runs the game with the mod, the Ally shows
and controls it, and play goes on from the progress on the Ally.

Wanted:

- The mod stays in the PC's Mods folder (`vgnToyBox`, the same files as the Ally's by SHA-256).
- The Ally's openSU offers the PC's copy although the game is installed on the Ally too, and starts it there with
  picture, sound, one pad and the mod.
- The vending machine, which wants a left click, can be worked from the pad through remote play.
- The Ally's saves are copied to the PC, both sides backed up first; what happens to progress made on either device
  afterwards is known before it is played in two places.

## 2026-12-23

- From the PC on the Ally it plays: Modding › The Neighbor › Toy Box, then Continue. Left click on a back button (L4)
  works the welcome screen and the vending machine, seen through a test pad, not yet with the Ally's own button. Sound
  reaches the Ally without loss.
- The Ally's saves went to the PC for that test and back out of it; nothing was written to the Ally's.
- The user wants the Ally to run the game through fumarole, not Steam. The Ally's fumarole takes its own copy of the
  files, and the saves from Steam's prefix are in fumarole's (both backed up in the save folder on the Ally,
  `before-fumarole`).

## 2026-12-24

fumarole's copy on the Ally starts to its main menu with the Workshop mod and the progress (plan 498). Left: the
player playing it there with the Ally's own buttons, a left click at the vending machine among them (L4).
