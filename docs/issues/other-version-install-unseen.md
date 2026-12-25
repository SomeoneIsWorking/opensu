---
id: 573
title: A game's page does not show the install of a version that is not its default
status: resolved
symptom: while a recomp installs, the page of its game, whose default is the disc, shows nothing of it; only the corner's download mark does
state_items: [S028]
tags: [ui, details, installs]
created: 2026-12-26
updated: 2026-12-26
---

Found 2026-12-26 in a hidden openSU with the recomps plugin's made-up game (550).

`ui::detailsOf` puts only the top version's install and update on the page; another version's are inside More.

Fixed 2026-12-26: `ui::detailsOf` puts the install or update under way of a version Play does not start on the page,
"Installing (Recomps)" with its progress. Shown in the hidden openSU with the made-up recomp (`game_details_test`).
