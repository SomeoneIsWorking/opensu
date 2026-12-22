---
id: 409
title: The interface looks bland, its menus all gray
status: resolved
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

## What is built

The tokens and what follows from a colour a theme leaves out are in `docs/design/interface-themes.md`;
the drawing is gpu2d's (`ui::Palette`, `RowLook::Grouped`, `Ground`, `Mark::chip`).

- Focused rows, tabs, buttons, switches and sliders take the gradient. White on the drawn cyan reads at
  2.0:1, so the fill under words is a deeper one (`#057DB4` to `#7857F2`, at least 4.5:1); switches and
  sliders, which hold no words, keep the drawn cyan.
- Rows that follow one another share a card on the ground's wash; Settings' tabs have coloured chips.
- A game's menu is headed by its wide art, else its cover, else the accent; every entry has an icon.
- Colour from the game (Settings, Appearance; on) in the four shipped themes; a player's theme with its
  own accent keeps it unless it sets `gameColours`. The colours are read once as the art is decoded, and the palette
  fades to them once the focus has rested.
- The page dots of Pages mode light in the accent, not green.
- Add is a dashed outline with a plus, in the grid and in rails, under every theme.
- The volume bar, the mapping card and the on-screen keyboard take the same accent.

## Seen

2026-12-22, hidden runs on Fedora's own library in all four shipped themes and the installed
0.7.2-524: Home on several games, Settings, a game's menu, details, Quick settings, the Guide menu,
Library's Add tile. Sepia art first gave olive menus; `theme::inGameColours` now takes yellows to
amber or green. The on-screen keyboard, the mapping card and an older player theme were not looked at.
