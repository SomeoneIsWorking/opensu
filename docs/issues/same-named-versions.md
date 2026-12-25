---
id: 572
title: Two discs of one game give rows that read the same
status: resolved
symptom: with a game's European and American disc in the library, More has two "Play (PlayStation)" and two "Make default (PlayStation)" rows, and Other versions says "PlayStation, PlayStation"
state_items: []
tags: [ui, details, versions]
created: 2026-12-26
updated: 2026-12-26
---

Found 2026-12-26 in a hidden openSU with the recomps plugin's made-up game (550), whose two discs differ only by region.

`ui::versionLabel` names a version by its console or store alone, so two of one console get one name.

Fixed 2026-12-26: `ui::versionNames` names a game's versions beside each other, so two of one console are told apart by
their dumps' tags ("PlayStation · USA"), else by the file's or folder's name. Shown in the hidden openSU with the
made-up recomp's two discs (`game_details_test`, `split_test`).
