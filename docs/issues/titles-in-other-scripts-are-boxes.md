---
id: 452
title: Titles in Chinese, Japanese or Korean show as empty boxes
status: open
created: 2026-12-23
---

# Titles in Chinese, Japanese or Korean show as empty boxes

Seen 2026-12-23 on Fedora in a hidden run: a Workshop item named "Rainbow Wastepacks" with a Chinese second half shows
six empty boxes in the path at the top and in its title.

openSU draws every text with its own typeface (Cal Sans) and has nothing to take a missing letter from. Workshop items
make it common; a game's own title would show the same. The fix belongs to the toolkit's text (gpu2d): a second typeface
asked for the letters the first one lacks.
