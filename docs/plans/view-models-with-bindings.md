---
id: 383
title: Screens read their state through view models with bindings
status: in-progress
created: 2026-12-20
---

# Screens read their state through view models with bindings

Asked 2026-12-20 (Fedora): the user wants the shell moved to a view-model structure with
bindings.

Today each screen owns its widgets and is told to redraw: `ShellApp` (`src/app/shell_app.cpp`)
calls `settingsScreen_.refresh()`, `details_.refresh()`, `devicesScreen_.refresh()` and so on
after every change that might touch them, so a missed call leaves a screen stale.

Target: each screen gets a view model that holds its state as observable values. Its widgets bind
to those values, so a change in the model updates every bound widget without `ShellApp` calling
`refresh()` by hand. Commands (buttons, menu entries) bind to view-model actions. One binding
mechanism serves the toolkit (`tk`).

Asked for again 2026-12-23 (Ally), after the volume keys left the Audio page's slider still (429):
the user takes that for a case this structure prevents.

## Design

- `src/observe/observable.hpp` is the one mechanism: `Observable<T>` is a value its owner sets,
  `subscribe` tells a watcher each change until its `Subscription` goes. One thread, the loop's.
- The owner of a value keeps it in an `Observable` and offers it to watch. Nobody else announces
  its change.
- What shows it subscribes. A screen's rows are built from the values; a change marks the screen
  to be built again before the next frame (`Screen::revision`).
- `ShellApp` connects the two once, at construction, and calls no `refresh` itself.

## Phases

1. The volume (`audio::SystemVolume::observed`): the Audio page, Quick settings and the volume
   display. With 429. Done 2026-12-23.
2. Settings: the owners whose hooks call `settingsScreen_.refresh()` in `shell_app.hpp` (19) and
   `shell_app.cpp` (7) hold what their rows read in observables, and Settings follows them.
   Brightness (`BrightnessControl::observed`, watched while Settings or Quick settings is open),
   the power profile and the sensors' readings (`SystemControls`) are done, with tests; not yet seen moving in the product.
   What the settings file keeps (`Preferences::observed`), a shortcut listening for its key, the
   Wii Remotes' fitting and the save share's secrets are done, with tests. So are the game
   settings, the mappings, the mouse mode, the integrations in force and the player profiles (their
   book changes on any thread, so `PlayerProfiles::service` tells a change on the loop), how LAN stands and who is around,
   and the ROMs and profiles of paired openSUs. The rest of the hooks are next.
3. Game details (`details_.refresh()`, 10 calls), then Devices (5).
4. The home screen and the top bar's values (`refreshShelf`, battery, Wi-Fi).
5. No `refresh()` is left for `ShellApp` to call.
