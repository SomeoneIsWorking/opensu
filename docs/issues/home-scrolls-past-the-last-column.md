---
id: 224
title: Home scrolls past its last column into empty space
status: resolved
created: 2026-12-05
updated: 2026-12-05
---

# Home scrolls past its last column into empty space

Status: fixed 2026-12-05.

The player, 2026-12-05 (Mac, Home's grid of the fedora host's games, Zuma Deluxe focused in the last
column): scrolling to the far end shows an empty part. At the far end the last column sits mid-screen with
the right third empty, and the first column is cut off at the left. Likely the same scroll range as
home-scrollbar-when-it-fits.md.

Cause: `src/ui/home_layout.cpp` `HomeLayout::computeMaxScroll` let Flow scroll until the last column
was centred (copied from iiSU), so a shelf that fit still scrolled and the far end showed empty
space. Fixed: Flow scrolls until the last column reaches the right edge, and not at all when every
column fits. Shown in a hidden run on Fedora at 1840x1110: Library's 26 tiles show no scrollbar, and
Home's far end ends at its last column.
