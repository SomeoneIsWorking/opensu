---
id: 591
title: A setting in a game's settings can no longer be set for all games, its console or its core
status: resolved
symptom: Game settings, any row; the choice always becomes this game's override
created: 2026-12-27
updated: 2026-12-29
---

# A setting in a game's settings can no longer be set for all games, its console or its core

Reported by the player 2026-12-27: the layered settings are broken. The defaults cannot be changed from a game's
settings any more; every change there only overrides for that game. They had not asked for this change.

Cause: `src/app/layered_editor.cpp:LayeredEditor::change` opens `GameValueSheet`, which writes the game's layer alone,
where it opened `SettingSheet`, which shows all games and each override in one place. dd74722ad (2026-12-23) did it, from
the design in `docs/plans/game-settings-split.md`. The agent proposed on 2026-12-02 that a game's page should only write
that game's overrides, and told the player so. They answered that they were too tired to think about it and to just do
something, which is a go-ahead for the split, not a choice of this part. What is left is Defaults for other games, last on the page, two screens away.

Fixed 2026-12-29 with [plan 627](../plans/a-value-for-every-level-from-game-settings.md): the rows open `SettingSheet` again and
`GameValueSheet` is gone.
