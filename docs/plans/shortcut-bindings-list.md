# Shortcuts: several bindings per action, added and removed

Asked 2026-12-03 (ROG Ally): "Instead of binding one input, add something to add, remove bindings
and explicit chord button support / Because shortcuts here apply to only UI (or they should) but
guide chords are global (also work in-game) / Guide chords should be in controls instead of top
level"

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
