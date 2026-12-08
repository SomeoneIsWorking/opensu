---
id: 187
title: The PCSX2 icon reads as "525" over a black box
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# The PCSX2 icon reads as "525" over a black box

Reported 2026-12-03 (ROG Ally), on our own PCSX2 mark (`plans/pcsx2-icon.md`): the custom icon looks
wrong: it reads 525 and has a black box

## Status

Fixed 2026-12-03: one outlined track bent into a 2 inside an outlined rounded square, nothing
filled; the isometric tilt went too, since at icon size it blurred.

## Observed

`assets/icons/pcsx2.svg`: three meandering tracks side by side read as the digits 5 2 5, and the
solid square under them is a filled black diamond among outline marks.

## Expected

A PCSX2 mark that reads as one shape, in the same thin outline as the app's other marks, with
nothing filled.
