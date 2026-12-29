---
id: 628
title: Button mapping lists only what is overridden, and an override or a chord is easy to remove
status: done
created: 2026-12-29
updated: 2026-12-29
---

# Button mapping lists only what is overridden, and an override or a chord is easy to remove

Asked 2026-12-29: that button mappings have levels is good, but taking something away again, a chord for example, is too hard.

- A level shows what it overrides; what it does not is hidden, not listed as unchanged.
- The mapping menu offers adding an override for a level, as a setting's sheet does
  ([627](a-value-for-every-level-from-game-settings.md)).
- Each override listed has its removal on it: remove the override (the level below decides again), or remove the mapping
  (the button or chord does nothing).
- A chord is removed from its own row, without opening it.

Built 2026-12-29: the panel of a button lists what all games have, then only what each level overrides, each row with × (X)
and Off (Y). Add override has a row per level for the button and each chord it can override, a removed one offered back with
its value; a chord with a button not listed starts from Add chord, a row per level. On a screen taller than wide the panel
is under the board at the screen's own size; the picker of outputs still scales with the board there.
