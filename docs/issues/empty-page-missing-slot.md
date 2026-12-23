---
id: 413
title: An empty set page has a hole where its first slot should be
status: resolved
symptom: Favourites with no games shows its empty slots but the first, a gap in the top left
state_items: []
tags: [ui, home]
created: 2026-12-22
updated: 2026-12-23
---

# An empty set page has a hole where its first slot should be

Seen 2026-12-22 in Channels Dark on Fedora, on the Favourites tab with nothing in it.

`HomeLayout::emptyCells` starts after `slots_`, which is 1 for a shelf of no items, so the first cell is
neither a tile nor a slot. It should start at the first cell when there are no items.

Fixed 2026-12-22: the cells left empty are counted from the items, so a page of none is all wells
(`home_layout_test`). Left to show: the Favourites tab with nothing in it, in Channels Dark.

Shown 2026-12-23 in a hidden run on Fedora, 0.7.2-619: Favourites with nothing in it, in Channels Dark, is all
wells, the first cell too.
