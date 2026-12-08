---
id: 213
title: A Game Server switch in place of the per-device "control games here" permission
status: planned
created: 2026-12-03
---

# A Game Server switch in place of the per-device "control games here" permission

Asked 2026-12-03 (device not stated): instead of a permission to remotely launch
games from here, a Game Server toggle: much the same, but it also
controls things like the tray icon's behaviour

## To build

- One Game Server switch for the device, in place of each paired device's "Lets <name> control
  games here": on, paired devices may start, continue and close games here; off, they cannot.
- The same switch decides the tray icon's behaviour (a device that serves games keeps running in
  the tray when its window closes).
- Relation to Share games here ([client-only-device](client-only-device.md)): to decide whether it
  joins this switch or stays apart, and report.

## Status

Not started.
