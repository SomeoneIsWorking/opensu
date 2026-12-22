---
id: 409
title: The interface looks bland, its menus all gray
status: investigating
symptom: menus, settings and panels are gray on gray with nothing standing out
state_items: []
tags: [ui, theme]
created: 2026-12-22
updated: 2026-12-22
---

# The interface looks bland, its menus all gray

Reported 2026-12-22: the whole interface is dull, the menus most of all, everything a shade of gray,
with no idea offered of what would fix it. What fixes it is for the design to find; it is drawn
together with the interface styles (408).

Also disliked, 2026-12-22: the green Add tiles.

Seen on Fedora, 2026-12-22: the default theme's accent is a gray (`#4D4655`,
`src/theme/interface_theme.hpp`), so focus, switches and sliders are gray; menus and Settings are white
rows on near-white; colour comes only from the games' and consoles' tiles.

## Design (drawn and approved by the player, 2026-12-22)

- The accent is the cyan to violet the focus ring already has, on every focused row, switch and slider;
  a focused row is filled with it, not outlined in gray.
- Rows of a page share one card with thin lines between them, not a white box each.
- Settings' categories each have a coloured icon; menu rows have icons; a game's menu is headed by its art.
- The ground is a soft wash of colour. With "Colour from the game" it and the accent come from the
  focused game's art.
- Add is a dashed outline in the accent colour with a plus, no filled green tile.
- Dark and light both, through the theme's tokens, so a player's theme can set them.
