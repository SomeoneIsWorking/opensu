---
id: 175
title: Shortcuts: several bindings per action, added and removed
status: done
created: 2026-12-03
---

# Shortcuts: several bindings per action, added and removed

Asked 2026-12-03 (ROG Ally): instead of binding one input, allow adding and removing bindings,
with explicit chord button support, since shortcuts here apply only to the UI while
Guide chords are global (in-game too); Guide chords belong in Controls, not at the top
level

## Status

Built 2026-12-03. Each action on Controls › Shortcuts and Controls › Guide chords opens a page of its
keys or chords: A on one removes it, Add a key (or Add by pressing) takes the next one pressed, a
chord can be named from two button lists (Hold, Then press), and Restore puts back the shipped
ones (`app/shortcut_settings`, `input/shortcuts` keeping each action's list). Shortcuts are keys
for the menus; Guide chords, which also work over a game, sit under Controls (built earlier).

## Asked for

- An action's shortcuts are a list: add a binding, remove one, rather than replacing the one.
- A binding can be a chord of buttons, set explicitly.
- Shortcuts apply to the interface only; Guide chords are global and work in a game too.
- Guide chords live under Controls, not at the top of Settings.
