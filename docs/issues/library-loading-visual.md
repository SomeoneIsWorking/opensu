# Library loading needs a spinner

Status: fixed in code, to be shown.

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
and the grid owns both empty-shelf headings. While loading and the shelf is empty, the grid paints
its first slot as an unfocused placeholder tile (the theme's glass chrome, or the `channel` style's
well) holding the cover spinner (`drawCoverLoading`: the Material indeterminate arc in the focus
ring's cyan, a third of the tile, turned by the grid's frame clock); in the XMB and Carousel the
tile stands where the rail's one tile would. It sizes with the tile, so with Interface size. It
goes when the first tiles arrive or every store has listed. The shell already draws every frame,
so the spinner adds one tile's draws and no frames. `/state` reports `libraryLoading` while it shows.

`home_screen_flow_test` (`anEmptyShelfSpinsWhileTheLibraryLoads`) covers when it shows and the
headings. Not yet shown in the product.
