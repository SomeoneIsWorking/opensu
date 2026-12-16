---
id: 295
title: Layout settings from a button on Home
status: done
created: 2026-12-15
updated: 2026-12-16
---

# Layout settings from a button on Home

Asked 2026-12-15 (Fedora): changing the sort or the layout should not need a trip to Settings.
Home has two buttons that open context menus; a layout settings button joins them, opening the
page's layout, sort and filters in place.

Relates to Quick settings' View tab (the page's sort and filters, `docs/plans/quick-settings.md`)
and the layouts of [home-layouts](home-layouts.md); one owner for those rows, shown from both.

## Design

- **The rows' one owner is `ShelfOptions`** (`src/app/shelf_options.*`): the layout, icon size,
  pin, sort, source, installed and hidden rows, and `rowsFor(section)`, the ones that do something
  on the page showing (Home shows its Home layout row, from
  [home-layouts](home-layouts.md), in place of Library's layout, and no pin). Settings shows the same rows, and
  Quick settings' View tab pins them by the ids `ShelfOptions` defines (`optionSortId` and the
  rest), so each row is built and acted on in one place.
- **The button**: X on Home and Library, F on a keyboard, or the Layout prompt in the bottom-right
  corner (tapped or clicked) opens the layout panel. Select and Start keep opening the focused
  tile's menu; X joins them as the third. X used to list the stores again; that moves into the
  panel as its last row, Refresh the library.
- **The panel** (`app::ShelfPanelScreen`): a toolkit overlay at the right edge, Quick settings'
  width and look, titled Layout and sort, holding `ShelfOptions::rowsFor` for the section showing
  and Refresh the library. A change is kept at once and seen on the shelf behind it, which stays
  in view to the left. B, X again or a tap beside it closes it.

## Progress

Built: the panel, X and F, the Layout prompt, Refresh in the panel, the View tab's pins named by
`ShelfOptions`' ids.

Proof: hidden run on the player's library. Home's bottom-left corner reads "Y Search, X Layout"
with a pad and "S Search, F Layout" after a key; X opens Layout and sort over the shelf (Icon size,
Sort by, Show, Installed games only, Hidden games only, Refresh the library); Sort by › Name
re-sorts the shelf behind it at once (Absolute Drift, Astro Bot, C-12 first); X or B closes it, F
opens and closes it, a tap on the prompt opens it and a tap beside it closes it. Focused tests:
`corner_hints_test`, `home_screen_flow_test`, `quick_layout_test`, `settings_controller_test`.

2026-12-16: with the Home layouts landed, X on Home opens Layout and sort led by Home layout
(Dense shown), then Icon size, Sort by, Show, the two filters and Refresh the library.
