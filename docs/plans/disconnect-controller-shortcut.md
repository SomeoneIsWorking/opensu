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
