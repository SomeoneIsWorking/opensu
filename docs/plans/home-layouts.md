---
id: 294
title: More Home layouts, with more room for games
status: done
created: 2026-12-15
---

# More Home layouts, with more room for games

Asked 2026-12-15 (Fedora): more layout options for Home, moving away from the iiSU-like layout,
which gives the games too little of the screen. Something in the spirit of Playnite's library views
(a dense grid, a list with details) is the direction; a design language only, no copy of its art or
layout.

The whole-interface part of this, which these layouts did not give, is plan 408
(`interface-styles.md`, 2026-12-22).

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
- **List with details** (second). A column of rows down the left of the band, each the tile's
  art as a small square, its name and a line under it (a game's store and where else it is, a
  folder's count); the focused row is banded and held two fifths of the way down. Right of the
  column the focused tile's art stands large with its name and lines: the store, the last time
  played, installed or not. Up and Down move a row, L1 and R1 a row too, and a drag
  scrolls. A rail of the grid (`ListLayout` beside Library's XMB and Carousel), so focus, art
  loading and presses are the rails' own.
- **Covers** (third). Dense with tiles of a box's cover, 2:3, a little taller than Dense's: a game's
  cover fills its tile, and art that is square or wide is cropped to it as the grid crops covers
  today.

All three are chosen where Scrolling and Pages are: Settings › Appearance › Home layout, and the
Layout panel's row on Home (plan 295, `ShelfOptions`), saved as `homeMode` (`dense`, `list`,
`covers`). The bands of plan 309 and every filter and sort apply unchanged, since a layout only
places the tiles `visibleShelf` gives it.

## Progress

- 2026-12-16 (Fedora, nested Gamescope, throwaway profile with 36 desktop-entry games): Dense is
  built (`config::HomeMode::Dense`, `HomeLayout::layoutDense`) and chosen from Settings ›
  Appearance › Home layout and the Layout panel on Home (`ShelfOptions::homeLayout`, which replaces
  the Scroll mode row). Frames: Scrolling shows 3 rows and 6 columns; Dense 4 rows and 8 columns
  filling the band from the top bar to the scroll track; Icon size 12 on Dense goes back to 3 rows
  of larger tiles.
- 2026-12-16 (same profile, the 36 games given 2:3 stand-in covers as chosen covers): List with
  details and Covers are built and on the same row. Frames: List shows ten rows with their covers,
  names and "Your games" beside the Super Nintendo card large in the pane; nine Downs move the band
  to Echo Quest, the column scrolled so it stands two fifths down, rows cut at the band above the
  corner prompts, and the pane shows its cover, "Not played yet" and "Installed"; Covers shows three
  rows of 2:3 covers, about 24 in view against Scrolling's 18, with the focus still on Echo Quest.

