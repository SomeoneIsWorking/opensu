---
id: 608
title: Game logos are drawn in other colours than their own
status: resolved
symptom: parts of a game's logo change colour on Showcase and other pages with a logo, seen on the Ally
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# Game logos are drawn in other colours than their own

Reported 2026-12-29, seen on the Ally: openSU recolours logos, it seems so that they read better, and it spoils them. A logo
keeps its own colours. No games were named.

Cause: `src/ui/logo_light.cpp` rewrote each logo's pixels as it was decoded: a dark logo was brightened (issue 426), and
on a light theme a logo's pale parts were turned to dark ink.

Fix: `src/ui/logo_backing.cpp` leaves the logo's pixels alone. Where the logo would not read, a soft glow (dark scene) or
shade (light scene) in the logo's own shape is drawn behind it; any other logo has nothing behind it.
