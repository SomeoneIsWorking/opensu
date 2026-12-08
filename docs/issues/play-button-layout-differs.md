---
id: 184
title: The Play button lays out unlike every other row
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# The Play button lays out unlike every other row

Reported 2026-12-03 (ROG Ally): the layouts are inconsistent: other menu items have text on the left and the icon on
the right, while the main Play button has the icon on the left and text in the centre

Status: fixed 2026-12-03. `ui/icon_widgets.cpp:IconButton::paint` draws the label at the row inset
on the left and the marks at the right end, as `IconItem` rows do; the page's Play is always an
`IconButton`, marks or not. Seen on the Ally (Tomba!, Ben 10).

- Rows on a game's page put their words on the left and an icon on the right.
- The page's Play button put the library mark on the left and centred its words.
- Expected: Play reads as the rows do, words on the left, marks on the right.
