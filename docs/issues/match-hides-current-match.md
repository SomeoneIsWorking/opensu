---
id: 286
title: Match a different game does not say which game is matched now
status: open
created: 2026-12-15
updated: 2026-12-15
---

# Match a different game does not say which game is matched now

Reported 2026-12-15 (Fedora): Match a different game offers other games to match, but nowhere shows
which game the entry is matched to now, so the player cannot tell whether the match is wrong.
Expected: the current match (its title, and its Steam app where it has one) shown with the choice,
on the details page and in Match a different game.

Owners: `src/ui/game_details.cpp` (the row), `src/app/cover_picker_*` (X in Choose artwork) and
the matcher of `docs/issues/own-games.md`. Not yet reproduced.
