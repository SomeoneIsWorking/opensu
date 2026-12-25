---
id: 559
title: Channels fills the screen, and its covers fill their tiles
status: in-progress
created: 2026-12-25
---

# Channels fills the screen, and its covers fill their tiles

Asked 2026-12-25: Channels' four columns leave too much of the screen empty, so the number of columns
should follow the screen; and the covers should fill their boxes where they can.

## Design

- The theme's rows set a tile's height and the width decides how many columns stand beside each other,
  four at least. A tile may be a little wider or narrower than the theme's shape so that the columns
  end at the page arrows instead of leaving a margin.
- A game's picture fills its tile. A wide picture of the game is taken before an upright cover, since
  less of it is lost to a wide tile: `HomeGrid::coverShape` asks SteamGridDB for landscape covers, as Wall
  asks for upright ones, and until one arrives the cover it has is cut to fill.

## Left

- Without a SteamGridDB key nothing wide is fetched. Steam has a wide picture of every game it sells
  (`header.jpg`), GOG and Epic have wide key images: take those first, no key needed.
