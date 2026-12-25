---
id: 383
title: Screens read their state through view models with bindings
status: done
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
2. Settings: the owners whose hooks called `settingsScreen_.refresh()` in `shell_app.hpp` (19) and
   `shell_app.cpp` (7) hold what their rows read in observables, and Settings follows them, all in
   `ShellApp`'s constructor. `ShellApp` calls it nowhere now. Done 2026-12-23, with tests. Seen
   on the desktop with the page open: Icon size and UI sounds changed from outside, the sensors'
   readings, and the volume keys. Not seen moving yet: a download's percent, the brightness keys,
   a paired openSU coming and going.
   What changes on other threads (`ProfileBook`, the downloads, Steam's libraries, the plugins) is
   put in its observable on the loop, in the owner's `service`.
   The emulators found on disk (`library::roms::Emulators`) cannot be compared, so no observable
   holds them: what is installed changes with a download's end
   (`EmulatorDownloads::Standing::finished`) or a Settings row's own action.
3. Game details, then Devices. `ShellApp` calls `details_.refresh()`, `installGames_.refresh()` and
   `devicesScreen_.refresh()` nowhere now; done 2026-12-23, with tests, not yet seen in the product: an open page following an
   install's percent, a cover picked for it, a save read and a profile switched.
   The page is built whole, so it follows through `observe::Follows` and is built once a turn of
   the loop (`DetailsController::service`), after every owner's own `service`.
   Of what changes often or is mostly other games' it follows only the part its game and its copies
   show: downloads and copies (each whole percent), installs on paired devices, shared saves, and
   covers landing. The rest (settings, mappings, profiles, the LAN, the shelf) has it built again
   on any change.
   It still builds itself again after Make default, whose order of versions is the page's own, and
   after a refused Start fresh, whose state file no owner watches.
   Devices follows Wi-Fi, Bluetooth, the settings, the stick lights' helper, the outputs, the shown
   screen's sound, the LAN's paired devices and, on the Controllers tab, the buttons held. It reads
   on its own what no owner watches: the batteries, Wii Remotes and Xbox adapters every 2 s while
   the Controllers tab shows, the adapters after its own rows act on one, and the screens as Display
   is reached or one is picked.
   Done 2026-12-23. Seen on the desktop: an open game's page followed its settings changed from
   outside, and Devices' tabs show as before. Not seen moving yet: an install's percent, a picked
   cover, a save read, a profile switch, a controller or Bluetooth device coming and going.
4. The home screen and the top bar's values (`refreshShelf`, battery, Wi-Fi).
   The library's games have one owner (`ListedLibrary`) and what Home shows of them another
   (`HomeShelf`), which follows the library, the preferences the shelf is made of (sort, filters,
   hidden games, Home's choices, folders), the style and the games running. A turn's changes build
   it once, before a game's page reads its tiles; `refreshShelf` is gone. Where the tiles of a change
   are read in the same turn (a probe, a press, X, Make default, another style) `catchUp` is asked
   for first, and builds only when something changed. Going to a tab, a folder or a search is a
   command (`show`), not a redraw.
   It does not follow the profile, a download or an install on their own: the shelf shows none of
   them, and what an install changes comes with the next catalog. Covers and wide art go to
   their tiles as they land.
   The clock, the date, the battery and the kernel's Wi-Fi have one owner (`MachineStatus`), which
   the top bar and Quick settings' status line follow; each read them for itself before. The top bar
   shows no Wi-Fi: Quick settings alone does, NetworkManager's (`WifiSession`) before the kernel's.
   Done 2026-12-23, with tests. Seen on the desktop: Home and Library in all four styles, picked
   while games show, look and stand as before, and the focused game keeps its place as Sort and
   Installed only change from outside. Not seen yet: a charger plugged in with Quick settings open,
   a game ending on Home, a store's games arriving with a tile focused.
5. No `refresh()` is left for `ShellApp` to call: what it calls so (`catalogLoader_`) reads the
   stores again. Quick settings has Settings read its rows again only as it opens, for the interface
   themes, the console art themes and iiSU's file on disk, which no owner watches; its own rows'
   changes come through what Settings follows. About's Updates line is followed too
   (`UpdatesController::summed`), which nothing told of before.
   Done 2026-12-23, with tests, not yet seen in the product: a row changed in Quick settings, an
   update found with About open.

2026-12-25, two paired openSUs in hidden runs: an open game's page counted a copy's percent up, Settings › LAN turned
to "Not on the LAN now" and "No other openSUs found" as the other one quit, and Home dropped a game's running mark as it
ended, each with nothing pressed. Done; the brightness keys, a charger and a controller coming and going are covered by
tests and the same structure, not watched.
