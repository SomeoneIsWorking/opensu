---
id: 383
title: Screens read their state through view models with bindings
status: planned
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

Recorded only; not started.
