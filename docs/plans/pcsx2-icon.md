---
id: 186
title: A PCSX2 icon of our own
status: done
created: 2026-12-03
---

# A PCSX2 icon of our own

Asked 2026-12-03 (ROG Ally), after seeing PCSX2's own icon on Ben 10's Play: a PCSX2 icon
that fits the app can be drawn instead of using that one

## Status

Built 2026-12-03: `assets/icons/pcsx2.svg`, `Icon::Pcsx2` through `ui::emulatorIcon`. A mark of
ours wins over the emulator's own picture (`runner_mark.cpp: emulatorMark`), for DuckStation too.
The first drawing (three meandering tracks and a filled square on a diamond) read as "525" over a
black box (`issues/pcsx2-icon-reads-525.md`); it is now one track bent into a 2 inside a rounded
square, all thin outline like the duck.

## Asked for

- A shipped PCSX2 mark drawn like the app's other marks (one colour, outline, tinted with the words),
  shown instead of PCSX2's own picture.
