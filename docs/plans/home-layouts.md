---
id: 294
title: More Home layouts, with more room for games
status: in-progress
created: 2026-12-15
---

# More Home layouts, with more room for games

Asked 2026-12-15 (Fedora): more layout options for Home, moving away from the iiSU-like layout,
which gives the games too little of the screen. Something in the spirit of Playnite's library views
(a dense grid, a list with details) is the direction; a design language only, no copy of its art or
layout.

## Design

Today Home has two layouts, both iiSU's (S005): Scrolling, one horizontal strip of square tiles,
and Pages, whole pages with peeks. Both size a tile from the screen's short side (at most 220 dp,
at least 150 px) and centre two to three rows in the band between the top bar and the dock; at
1280 x 800 a full Scrolling Home shows three rows of about 195 px tiles, about 18 in view; a
short library gets fewer rows centred in the band, the rest of the screen ground.

The new layouts give that ground to games. They follow Playnite's library views in spirit (many
covers at once; a list whose focused game shows its details beside it) and keep openSU's own look:
the theme's tiles, ground, focus ring and type, the top bar's title pill naming the focused game,
the dock and the corner prompts.

- **Dense** (first). The Scrolling strip with smaller tiles that fill the whole band: a tile about
  two thirds of Scrolling's, as many rows as fit between the top bar and the dock (up to 6), stretched so the
  rows meet both edges, the gap scaled to the tile. At 1280 x 800 that is four rows of about 150 px, about 32 tiles in view. Moving, paging, the focus grow and the domino entrance are Scrolling's; the icon
  size setting still scales the tiles. A layout of the grid (`HomeLayout`), not a new widget.
- **List with details** (second). A column of rows on the left, each a small cover, the title, the
  store or console mark and the last time played; the focused game's hero art, cover, play time,
  saves and Play on the right, read from what the details page already shows (no second source).
  For a big library browsed by name; Up and Down move a row, L1 and R1 a screen.
- **Covers** (third). Dense with tall covers (2:3) where a game has one, a square tile where it does
  not, for libraries with box art.

All three are chosen where Scrolling and Pages are: Settings › Appearance › Home layout, and the
Layout panel's row on Home (plan 295, `ShelfOptions`), saved as `homeMode` (`dense`, then `list`,
`covers`). The bands of plan 309 and every filter and sort apply unchanged, since a layout only
places the tiles `visibleShelf` gives it.

## Progress

- 2026-12-16 (Fedora, nested Gamescope, throwaway profile with 36 desktop-entry games): Dense is
  built (`config::HomeMode::Dense`, `HomeLayout::layoutDense`) and chosen from Settings ›
  Appearance › Home layout and the Layout panel on Home (`ShelfOptions::homeLayout`, which replaces
  the Scroll mode row). Frames: Scrolling shows 3 rows and 6 columns; Dense 4 rows and 8 columns
  filling the band from the top bar to the scroll track; Icon size 12 on Dense goes back to 3 rows
  of larger tiles.
- Next: List with details, then Covers.
