---
id: 422
title: Showcase shows square covers on a blurred copy of themselves although tall ones exist
status: resolved
symptom: In Showcase a game's tile holds a small square cover with a blurred copy above and below it
state_items: [S070]
tags: [showcase, artwork]
created: 2026-12-22
updated: 2026-12-23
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

The blurred copy's own cause: Showcase's cover drawing (now `src/ui/cover_painter.cpp:CoverPainter::paintArt`)
took the Channel tiles' rule (`artBox`), which stands a cover whole once a crop would cut a quarter, and a square
in a 2:3 tile loses a third. Built: covers have their own rule (`tile_geometry.cpp:coverBox`, whole only when
over about a third would go), a plain card behind a whole one, and Appearance > Behind covers that do not fit
for the copy, which the Channel tiles follow (`tile_painter.cpp`). Seen on the Ally in Showcase and Wall, and in
the Channels theme both ways. A square cover with none taller, as a PlayStation box, loses its sides' letters.

Seen 2026-12-23 on the Ally's library in Showcase and Wall, at 1920 x 1080 and 1280 x 800: Hello Neighbor, Baba Is
You, Undertale, Axiom Verge 2 and Cat Quest II have Steam's tall covers with their whole titles. A game whose
tall cover is still being looked for shows its square one, cut at the sides, until it comes.
