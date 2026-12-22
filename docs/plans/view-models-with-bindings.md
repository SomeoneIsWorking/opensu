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
the user takes that for a case this structure prevents. Started with the volume, then the other
values `ShellApp` pushes by hand, one owner at a time.
