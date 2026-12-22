---
id: 397
title: X shows the library flat; the Layout panel moves to Select
status: done
created: 2026-12-22
---

# X shows the library flat; the Layout panel moves to Select

Asked for 2026-12-22 (Fedora): the Layout panel should be on Select instead of X, and X should switch to a flat view,
where the games inside subfolders are listed together.

## Today

`src/ui/corner_hints.cpp` prompts X as Layout (sort, filters, refresh). Select and Start both open the focused tile's
menu (`docs/guide/controls.md`), so Start keeps the menu and Select is free.

## Design

- Select opens the Layout panel, with its prompt in the corner. Start, the Menu key and right click open the tile's menu.
- X turns the flat view on and off for the page shown. Flat, its folders are gone and every game in them, at any depth,
  is listed once with the page's own, under the same sort, filters and search. The prompt names what X does next: Flat
  or Folders.
- Inside a folder, X flattens that folder's subfolders only.
- The choice is kept per page across restarts, and the game in focus stays in focus when its tile is still there.
- X keeps its other meanings elsewhere (forget a device, the keyboard, the browser). On the keyboard, F goes with the
  flat view; the Layout panel needs a key of its own.
- The guide, the prompts and the button hints change in the same commit (`interface_input`, `corner_hints`).

## Progress

Built 2026-12-22: `library::flatShelf` and `FlatPages` (the pages kept flat, `flatPages` in `settings.json`),
`ShellApp::toggleFlat`, and the prompts. On the keyboard Tab is Select, so Tab opens Layout; the Menu key and Shift+F10
go with Start. Tiles that open no folder (Giveaways, Add) stay, after the games.

## Done when

On Library with nested folders, X lists every game once and X again brings the folders back, and Select opens Layout.

Seen 2026-12-22 on Fedora (0.7.2-465): X on Library lists the games flat and X again brings the folders back, the
prompt reading Flat and Folders, and Select opens Layout and sort.
