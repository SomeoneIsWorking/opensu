---
id: 494
title: The XMB and Carousel library layouts go
status: done
created: 2026-12-23
updated: 2026-12-23
---

# The XMB and Carousel library layouts go

The player finds these two of Library's layouts not good and wants them removed (2026-12-23).

## Design

- Library in iiSU's style has its one grid. The Library layout setting, its Quick settings row and what cycles through
  the layouts go with the two, as one choice is no choice.
- A settings file that names either keeps loading, with the grid.
- What only they used goes too: their rails, painter, motion, sounds and tests. Home's layouts stay.

## State

Built 2026-12-23. `library::LibraryMode`, the `libraryMode` setting, the row and `/state`'s `libraryMode` are gone, with
the two layouts, their painter, the folder's card and the recoloured Library icon they alone drew. Home's List layout was
laid out beside them and stays, in `ui/list_layout` and `ui/list_painter`. The next save of a settings file that names a
layout drops it. A Quick settings layout the player changed keeps the pin, which shows nothing outside Customize, where it
can be removed.
