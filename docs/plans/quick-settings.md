---
id: 95
title: Quick settings
status: done
created: 2026-11-26
updated: 2026-12-26
---

# Quick settings

A panel down the right edge of the screen with the settings a player changes mid-game. The player
decides what is in it, not openSU.

## The player's design

As the player put it:

- Either every setting is in Settings, or there is a quick menu panel on the right.
- Nobody should have to decide what goes in the quick menu, and an add-to-quick-menu option on every
  setting is not wanted either; then: a Customize button in Quick settings lets the player customise
  its tabs (icons only), categories and items.
- The defaults would be volume, brightness, power and so on.
- What was agreed when this was filed (#54, 2026-11-24): default tabs "System: volume, mute,
  brightness, power profile, Bluetooth, night light. Game: that game's settings. This replaces the
  side panel next to the Guide. View: the page's sort and filters. Device: pad battery and the
  Ally's lights and sticks. Every setting also lives in Settings, and the Guide keeps only places
  and actions."
- The player can add anything from Settings to the quick menu.
- Reordering should be more intuitive, as in an edit mode where an item is grabbed and moved up or
  down.
- The quick settings part of the Guide menu was not removed.
- A pin can be added there, as long as the design stays: Quick settings with an edit option and icon
  tabs.

So: icon-only tabs; each tab holds categories; each category holds items, and an item is any
Settings row; an edit mode (Customize) arranges all three by grabbing and moving; Settings rows can
also be pinned from Settings itself; the Guide menu has no quick rows.

## Design

- **Layout, `settings::QuickLayout`** in `settings::Settings::quickSettings`: tabs in order, each an
  icon name and its categories; a category is a name and its items; an item (`QuickPin`) is a
  Settings page id and a row id there. Unset means the default layout, so a new default reaches a
  player who never customized. The default tabs are the ones agreed above: System (volume, mute,
  brightness, power profile, Bluetooth, night light), Game (the running
  game's settings, replacing the Game settings panel beside the Guide), View (the page's sort and
  filters) and Device (pad battery, the Ally's stick lights and sticks).
- **`app::QuickLayoutEditor`** owns every change to the layout (add, remove, move, rename, change
  icon, pin, unpin) and saves through `Preferences`. Nothing else writes `quickSettings`.
- **An item is a live Settings row.** The panel looks each pin up through
  `SettingsController::page(page)` and draws that row with `ui::addRow`; A, Left/Right and sliders
  go back to `SettingsController::run`/`setLevel`, so a quick item behaves exactly as it does in
  Settings. A pin whose row this machine does not show (no backlight, no PowerStation) is skipped
  and kept, for another machine. Rows that ask a question first, pages, folders, facts and
  headings cannot be pinned.
- **`app::SystemControls`** owns the machine's own controls (volume, mute, brightness, power
  profile, interface size, night light, the screen's turn, stick lights) as Settings rows on
  Audio, Appearance, Power and Controls, the only place they are set. Playing as is a choice at
  the top of Settings › Profiles, and Hidden games only a row on Settings › Library, so every row
  the Guide's card had is a Settings row the panel can hold.
- **The panel (`app::QuickSettingsPanel`, `QuickSettingsScreen`)**: an overlay at the right edge
  (the whole width on a narrow screen). Down its left side, the tabs as icons only; LB/RB step them,
  and moving onto one or a tap picks it. Beside them the chosen tab's categories, each a heading over its items, scrolling when
  tall; at the end, Customize. Back, Start or a tap beside it closes it; the Quick settings shortcut
  (Guide + A, Ctrl+Tab) opens and closes it. The game is not held, so a change is heard and seen as
  it is made.
- **Status**: on the title's row, Wi-Fi, the machine's battery and the clock
  (`QuickSettingsPanel::status`, `ui::StatusMarks`), so they can be seen over a running game,
  where the top bar is not drawn (#293).
- **Customize (edit mode)**, from the Customize row or View/Options on the panel:
  - every tab, category and item is a plain row; A grabs it and A again drops it; while grabbed,
    Up/Down move an item (across categories at their edges), a category or a tab, and LB/RB a tab;
    B puts a grabbed thing back where it was, else leaves edit mode; a tap on another place drops
    a grabbed thing there;
  - X removes the focused item, category (with its items) or tab (with its categories);
  - Y on a category renames it on an entry card;
  - Y on a tab changes its icon, from the icon list;
  - each category ends with "Add a setting", which browses Settings' categories and pages and adds
    the picked row to that category; the tab ends with "Add a category"; the tabs end with a
    "+" tab; Done leaves edit mode.
- **Pinning from Settings**: View/Options on a pinnable Settings row adds it to the first tab's last
  category, or takes it out of Quick settings when it is in; the hint names which, and a toast
  says it was done.
- **Icons** are openSU's own drawings under `assets/icons/quick/`, drawn as tinted masks.
- **The Guide menu** keeps only places and actions: no quick rows, no Game settings panel beside
  it.
- The volume display stays hidden while the panel is open, its Volume item being the display.

## Built and not yet built

Built: the layout and its editor, the System, Game, View and Device tabs, the panel with icon tabs
and Customize, Add a setting, the icon list, View-to-pin in Settings, and the Guide without its
card.

The Game tab (`QuickTab::game`) lists the running game's setting categories through the layered
editor's own `EditorPages`, each opening that category's editor page as a panel beside it; Game
settings in the Guide closes the menu and opens Quick settings there. It is always in the layout
(second in one kept without it), moves and changes its icon, but is not removed and holds no
categories of its own. Single game settings are not pinned into other tabs: a pin is a Settings row,
and the game's rows are the editor's.

Some pins gather rows rather than name one (`QuickLayoutEditor::gathered`), and act through
`DevicesController`:

- Controllers on the Device tab (`padsPin`, page `controllers`): each connected pad as Settings ›
  Controllers shows it (`DevicesController::padRows`: its name, player and battery, the buttons
  held), or "No controller connected"; and Disconnect controllers (`disconnectPin`).
- Bluetooth and Wi-Fi on System (`bluetoothPin`, `wifiPin`): the page's switch, "Checking" until
  BlueZ answers, nothing on a machine without an adapter. The radio is read while the tab in view
  holds it (`QuickSettingsPanel::shows`), as it is while Settings shows its page.

Add a setting has each at the top of its page. A pin saved on a page that has since been merged or
renamed is read as the page its row is on now (`settings.cpp`).

Everything agreed for Quick settings is built.

## Compact layout (asked 2026-12-20, the Ally)

The player finds the panel wastes space and wants it laid out like Steam's quick settings:

- The tabs run down the left side, as Steam's do, instead of a row of their own.
- The header today takes several rows: a Quick settings title, then the time, battery and Wi-Fi
  each on a row, then the tabs. The title, battery and Wi-Fi share one row instead, battery and
  Wi-Fi as icons with a small percentage beside each.
- Wi-Fi shows its icon alone by default, without a percentage.
- The items are not each on a card of their own, which also takes too much room.

Asked for again on 2026-12-26: it had been written down here and never built. Built that day: the
tabs' column (`TabRail`), the one-row header, and rows straight on the panel with a thin line where
two meet (`FlatRows`). The clock stays, at the end of the title's row, since no other clock shows over
a game (#293). Wi-Fi's icon fills to the signal's strength; Settings › Appearance › Wi-Fi signal in
percent (`Settings::wifiPercent`, off) puts the number beside it.

## Proof

The compact layout, 2026-12-26: seen in the installed 0.7.2-999 on the desktop and on the ROG Ally,
where Wi-Fi and the battery show beside the clock.

Hidden run with its own config: the panel opens with the default tabs and categories; Customize
grabs Volume and moves it under Brightness; adds a tab with another icon and a category on it,
renames the category, adds Night light from Settings › Appearance through "Add a setting"; Options
on Settings › Audio › Mute takes it out; the Guide menu shows places and actions only. Focused tests:
`quick_layout_test`, `config_test wifi-stand-in`, `system_controls_test`, `guide_menu_controller_test`,
`settings_controller_test`, `settings_test`, `shortcuts_test`.

## Later

- Wi-Fi and a performance overlay, once either has a backend.
