---
id: 662
title: A shelf of search results does not say what was searched
status: resolved
symptom: after a search the Showcase layout heads the games with "Results" and nothing shows the words typed
state_items: []
tags: [ui, search]
created: 2026-12-30
updated: 2026-12-30
---

# A shelf of search results does not say what was searched

Reported 2026-12-30 (Mac, Showcase): the games found stand under "Results" alone, so the player cannot tell that it is a
search, or for what.

Cause: `src/library/shelf_rows.cpp:gamesTitle` named every search's row "Results", and Showcase, unlike the other
layouts, draws no trail or place title that carries the words. The row now reads: Results for “res”.
