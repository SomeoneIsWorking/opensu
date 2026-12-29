---
id: 614
title: The interface theme comes first and decides which interface styles there are
status: planned
created: 2026-12-29
---

# The interface theme comes first and decides which interface styles there are

Asked 2026-12-29 (PC), looking at pictures of the themes: the theme is the top choice, and the interface styles (Tiles,
Showcase, Wall, Split) come under it, since a theme may not work with every style.

## Design

- Settings › Appearance starts with Interface theme and Dark mode. Interface style comes after them and offers only what the
  theme shown supports. A theme with one style has no such row.
- `theme.json`: `home.styles` lists the styles a theme supports; without it, all of them. `home.style` stays the one it opens in
  and has to be in the list. `--check-theme` refuses a list without it or with an unknown name.
- Picking a theme shows it in its own style. A style the player picks is kept for that theme, so going back to a theme brings
  back how it was left. Until now one saved style covered every theme, so a theme's own layout was not seen by a player who
  had ever picked one.
- An existing saved style carries over to the theme in use at the first start, where that theme supports it.
- What a style's settings hold (cover size, Home layout, the dock) stays as it is.
- The themes page and the themes' repository say which styles a theme has, and the themes there state theirs.

## Styles of a theme's own

Floated the same day: a theme may bring an interface style of its own, beside or in place of the built-in ones. Comes after the
part above, and needs its own design first:

- `theme.lua` only draws shapes today. A style also places the tiles, moves the focus, scrolls and answers touch, so it needs a
  `layout` part: from the shelves, the sizes and the focus it returns where each tile goes, how large, and which one each
  direction leads to. openSU keeps drawing the tiles, the art, the menus and the input, so a style cannot break those.
- A style in a theme is listed under Interface style by the name the theme gives it, and works at every screen size the
  built-in ones do. A layout that fails or loses the focus falls back to the theme's built-in style, and the log says why.
- Proof is one of the built-in styles written this way, with the same picture and the same steps as the built-in one.
