---
id: 223
title: Home's scrollbar shows when every tile fits
status: resolved
created: 2026-12-05
updated: 2026-12-05
---

# Home's scrollbar shows when every tile fits

Status: fixed 2026-12-05.

The player, 2026-12-05 (Mac, Library home with four tiles: Steam, fedora, Giveaways, Add):
the scroll bar shows even when everything fits. The bar runs the full width under the row though nothing
is off screen.

Cause: `src/ui/home_layout.cpp` `HomeLayout::computeMaxScroll` let Flow scroll until the last column
was centred (copied from iiSU), so a shelf that fit still scrolled and the far end showed empty
space. Fixed: Flow scrolls until the last column reaches the right edge, and not at all when every
column fits. Shown in a hidden run on Fedora at 1840x1110: Library's 26 tiles show no scrollbar, and
Home's far end ends at its last column.
