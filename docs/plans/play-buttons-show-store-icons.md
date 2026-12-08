---
id: 181
title: Play buttons show the library's icon
status: done
created: 2026-12-03
---

# Play buttons show the library's icon

Asked 2026-12-03: Play buttons show the library's icon (as on the tile), and Remote options
show both the remote and the library icon, such as Steam + Remote

## Status

Built 2026-12-03. Every Play and Install (the page's button, More's ways to play, another Painted
Wall's play row, a tile's menu Launch or Install) draws the game's runner mark (`ui::runnerMark`, the
tile's badge: store icon, Linux, AppImage or Wine, an emulator's picture or initials); one that
streams draws the stream icon after it (`ui::playMarks`, `ui/icon_widgets`).

## Asked for

- Each Play button on a game's page shows the icon of the library it plays from, as the tile does.
- A remote way to play (Play on <host>) shows both icons: the library's and the remote one (for
  example Steam + Remote).
