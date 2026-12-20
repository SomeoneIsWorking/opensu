---
id: 260
title: The Favourites tab's star does not match the dock's other icons
status: resolved
created: 2026-12-08
updated: 2026-12-08
---

# The Favourites tab's star does not match the dock's other icons

The player, 2026-12-08 (device not stated), with a crop of the dock (Home, Library and the
Favourites sticker star, both unchosen and chosen): the star's outline looks thinner than the others.

The player, 2026-12-08 (device not stated), with a crop of the dock's Favourites tab, a flat purple
outline star: this icon does not match the rest.

The tab icons beside it, Home and Library, are coloured, filled drawings (`home.svg`,
`library.svg`). The star is the folder icon `folder/star`, a one-colour 24 px stroke drawing drawn
as a mask.

Expected: a folder's tab in the dock is drawn in the same style as Home and Library.

## Fix

A folder's tab is drawn as a sticker in the style of Home's icon: `svg::rasteriseSticker` builds it
from the folder icon's own strokes.
- Layers: the edge colour as a shadow below, a thick rim in the body's gradient, the shapes filled
  white, and on the white the strokes the icon marks `class="detail"` (a clock's hands, a pad's
  buttons), drawn in the gradient.
- `ui::IconAtlas::sticker` caches it; `DockPainter` draws it in Home's colours, and in
  `home_selected.svg`'s when the tab is chosen (`folderSticker`, `folderStickerChosen`).
- Every folder icon renders as a sticker (`vector_icon_test`, `testFolderStickers`).

Shown on Fedora 2026-12-08 in a hidden run on a fresh profile: the dock's Favourites star is a
white star in a violet gradient rim over a darker edge, the same build as the Home house beside it.
Chosen through `/tab`, its rim turns violet to blue as Home's does (`scratch/spinner/dock-both.png`).

## The thin outline

The sticker was framed on the icon's whole 24-unit grid, so the grid's empty margin shrank the star
(and its rim) in the dock's box, while Home's drawing is framed tight on its shapes.
`svg_raster.cpp:stickerOf` now frames the sticker on the icon's path bounds (nanosvg's) plus the
rim, as Home's file is. Shown on Fedora 2026-12-08 in a hidden run on a fresh profile: the star
stands as tall as the house beside it with a rim of the same weight, unchosen and chosen.
