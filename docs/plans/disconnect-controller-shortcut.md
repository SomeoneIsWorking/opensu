---
id: 332
title: Disconnect a controller from Quick Settings and a Guide chord
status: planned
created: 2026-12-16
---

# Disconnect a controller from Quick Settings and a Guide chord

The player, 2026-12-16, on Fedora: they should be able to add "disconnect controller" to Quick
Settings and to a Guide chord. Neither is possible today. The shortcut actions in
`src/input/shortcuts.hpp` have no disconnect, and Quick Settings has no such row.

## Design

- A new shortcut action, Disconnect controller, that disconnects the controller that pressed it.
  It can be bound to a Guide chord like the other actions.
- A Quick Settings row the player can add, which disconnects the controller that pressed it.
- It uses the same disconnect as the devices screen (one owner), and it is a disconnect the player
  chose, so no error toast (issue 330).

## More chord actions (2026-12-16)

The player asked why the chord mapping offers so few actions: Quick settings, volume, mute, the four
game actions, Devices, Home, Downloads, Keyboard and Guide to the game. A chord can only run an
action in `input::Action`, and each action was added one at a time with its own handler. The
design: anything the Guide menu or Quick Settings can do can also be put on a chord, taken from
those menus' own entries instead of a second list. That covers disconnect controller, screenshot,
switching between running games, the stage's FSR and fit, brightness and performance overlays.

The player, 2026-12-16: a Guide chord must offer every option that button mapping offers, as well
as the menu actions. The chord picker and the button-mapping picker share one list of what a press
can do (the mapping's targets plus the Guide and Quick Settings actions); neither keeps its own.
It works both ways (the player, 2026-12-16): button mapping also offers every chord action (Quick
settings, volume, game actions, Devices, Home, Downloads, Keyboard, Guide to the game, disconnect
controller, and the rest). Both pickers show the same complete list.
They are the same menu, too (the player, 2026-12-16): chord mapping and button mapping open one
picker screen, not two pickers with the same contents.
