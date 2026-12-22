---
id: 250
title: Library loading needs a spinner
status: resolved
created: 2026-12-08
updated: 2026-12-22
---

# Library loading needs a spinner

Status: resolved. Fixed 2026-12-08 (1625b568f, 000fdeb82): the spinner alone, no heading, shown in a
hidden run.

The player, 2026-12-08 (device not stated), with a crop of Home's "Loading your library" heading
pill: that text is not needed.

The player, 2026-12-08 (device not stated), on Home's loading spinner: it should be in the middle,
not a tile itself.

The player, 2026-12-08 (device not stated): library loading needs a better visual, such as a spinner.

Expected: while the library loads, a spinner (or a comparable moving sign) shows that it is working.

## What showed before

A store whose first listing is not in is `Availability::Loading` (`library::assemble`); a reload
keeps each store's previous listing until the new one lands (`CatalogLoader::take`), so only the
first listing ever shows as loading. While it does:

- Home at startup (the default view) has nothing on its shelf, so `HomeGrid` drew no tile at all
  (`home-empty-cell-at-startup.md`): an empty canvas with "Loading your library" in the heading
  pill, set by `ShellApp::finishShelf` from `library::anyLoading`. `/state`'s `status` read
  "0 games · 0 installed".
- Library's store tile read "Loading" in place of its game count, and the store's top-bar badge
  spun (`LauncherBadgePainter`, `ServiceState::Starting`).

Nothing moved on Home itself.

## Fix

`ShellApp::finishShelf` tells the grid `HomeGrid::setLibraryLoading(library::anyLoading(sources_))`,
and the grid owns the empty shelf's heading: none while loading (the player, above: the text is
not needed), "Nothing here yet" once every store has listed. While loading and the shelf is empty,
`HomeGrid::drawLibraryLoading` draws the cover spinner (`drawCoverLoading`: the Material
indeterminate arc in the focus ring's cyan, turned by the grid's frame clock) alone in the middle
of the space between the bars, with no tile around it. It is a third of a tile's size (the grid's
cell, or the rail's one tile in the XMB and Carousel), so it scales with Interface size. Until the
player's 2026-12-08 note it was drawn inside a placeholder tile in the first slot. It
goes when the first tiles arrive or every store has listed. The shell already draws every frame,
so the spinner adds one ring's draws and no frames. `/state` reports `libraryLoading` while it shows.

`home_screen_flow_test` (`anEmptyShelfSpinsWhileTheLibraryLoads`) covers when it shows and the
headings.

A store tile still listing for the first time shows a small spinner on its count's line, in the
count's ink, in place of the word "Loading" (`HomeGrid::fillContent` marks the launcher loading;
`TilePainter::paintCard` draws `drawLineLoading`).

Shown on Fedora 2026-12-08 in a hidden run on the real library with an empty cache folder (a first
start): Library's Steam, Epic and GOG tiles spun on their count lines until each store listed.
Home's empty-shelf spinner was not seen there: the player's own games list 30 ms after the shell
starts, so the shelf is empty for too short a time to show.

Shown on Fedora 2026-12-08 (hidden run, a fresh profile whose ROM scan was still listing): Home
read "Loading your library" with the cyan spinner alone at the centre of the space between the bars,
no tile around it (`scratch/spinner/loading.png`).

Shown again on Fedora 2026-12-08 after the heading went (hidden run, a fresh profile, the ROM scan
still listing): the top bar holds only Home, the Downloads badge and the clock, with no heading
pill, while the spinner turns in the middle (`scratch/spinner/loading2.png`).
