---
id: 263
title: The Ally looks blurry and Icon size does nothing
status: open
created: 2026-12-08
updated: 2026-12-08
---

# The Ally looks blurry and Icon size does nothing

The player, 2026-12-08 (device not stated, about the Ally): the Ally looks blurry and the icon size setting does
not work.

Expected: Painted Wall on the Ally draws sharp at the screen's own pixels, and Settings' Icon size
changes how large the shelf's tiles are.

## Icon size

The Ally runs the Channels theme, whose Home is a set page (4 x 3 channels).
`ui/home_layout.cpp:HomeLayout::layoutSetPage` sized its cells to fill the page and never read the
icon level; a test held that on purpose ("the icon size leaves a set page alone"), a rule of
ours, not the player's. Now an icon size off the default scales a set page's cells, never past one
the page can hold, and the page holds as many as then fit (`docs/design/interface-themes.md`, "The
page"). Shown on Fedora 2026-12-08 in hidden runs under Channels at 1920x1080: the default level
shows the 4 x 3 page, level 20 two large channels to a page.
