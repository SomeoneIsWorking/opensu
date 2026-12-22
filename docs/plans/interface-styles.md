---
id: 408
title: Entirely different interfaces to choose from, with more room for games
status: in-progress
created: 2026-12-22
---

# Entirely different interfaces to choose from

Asked 2026-12-22, correcting 294: the layouts wanted, Playnite's being the example, are whole
interfaces that look and work differently from each other, some giving much more of the screen to
games. 294's Dense, List and Covers only changed the tiles' shape and number inside the same screen:
the top bar, the dock, the corner prompts and the margins stayed.

## Design

A style decides the whole screen: where navigation is, what the bars show or whether there are any,
how games are laid out, how a game's details appear and how the pad moves through it. The interface
theme (66) stays its own choice: colours, type and sounds apply to every style. Playnite and the
like are a direction, no art or exact layout is copied.

- **iiSU**: today's interface, still the default, with 294's layouts as its options.
- **Wall**: covers from edge to edge, scrolling down, with no dock and no floating bars. A narrow
  sidebar of icons on the left (Home, Library, the folders, stores, consoles, Settings) opens to
  names when the focus enters it with Left. One thin line on top has the place's name, the number of
  games, sort and search at the left and the clock and battery at the right; it scrolls away with
  the covers.
- **Showcase**: the focused game's wide art fills the screen, its name, last played, play time and
  store over it at the left, Play and its options under them. Below, rows of covers one under the
  other: Continue playing, Favourites, then a row per folder, store and console. Up and Down change
  the row, Left and Right the game.
- **Split**: a narrow list of names on the left, the full height of the screen, many games at once,
  grouped by first letter, with L2 and R2 jumping a letter. The rest is the focused game's own page:
  wide art, cover, its actions, play time, where it is installed, its saves and versions, without
  opening anything.

Settings › Appearance › Interface style and the Layout panel (295) choose it. Every filter, sort, band
and folder works in each, since a style only presents what the library gives it. Touch, pointer, pad
and keys work in each, and a narrow or tall screen has a form of its own.

## Phases

1. Pictures of the three at 1280 x 800 and on a television, before any code.
2. The seam: what the shell draws around the shelf (top bar, dock, prompts, grid) becomes one style
   object with today's as the first.
3. Showcase first, then Wall, then Split, each usable from start to a running game before the next.

## Progress

- 2026-12-22: the three are drawn and were shown; the player likes Showcase very much, the game's wide
  art filling the screen above all, so it is built first. Its art has to be there for games from
  every store and console, not only Steam's, whose library brings wide art and logos.
- 2026-12-22: the player approved every drawing: Showcase, Wall, Split and the coloured menus (409).
  They are built as drawn.
