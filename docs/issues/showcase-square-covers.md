---
id: 422
title: Showcase shows square covers on a blurred copy of themselves although tall ones exist
status: investigating
symptom: In Showcase a game's tile holds a small square cover with a blurred copy above and below it
state_items: [S070]
tags: [showcase, artwork]
created: 2026-12-22
updated: 2026-12-22
---

# Showcase shows square covers on a blurred copy of themselves although tall ones exist

Reported 2026-12-22 from a picture of Cat Quest II's tile in Showcase: the player does not want covers shown so.

Cause: `src/app/steamgriddb_covers.cpp` looks for a square SteamGridDB cover for every game whose own cover is
of another shape, since iiSU's tiles are square, and `src/artwork/cover_overrides.cpp:CoverOverrides::apply` puts
it in place of the game's own cover whatever the style. Showcase's tiles are tall, so the square cover does not
fill them, and `src/ui/showcase.cpp:paintGame` puts it on a blurred copy. Steam's own tall cover of the game is
there, unused.

Fix: a home style says the shape of its tiles; a fitted cover is used only in a style of its shape, and looked
for in the shape the style has. The player's own choice stays in every style. A cover that still does not match
fills the tile when little is cut away, else stands whole on a plain card.

Added by the player the same day: the blurred copy can stay as a choice, on the Channel tiles too, but off by
default. So it is one Appearance setting for every style.
