---
id: 452
title: Titles in Chinese, Japanese or Korean show as empty boxes
status: resolved
created: 2026-12-23
updated: 2026-12-23
---

# Titles in Chinese, Japanese or Korean show as empty boxes

Seen 2026-12-23 on Fedora in a hidden run: a Workshop item named "Rainbow Wastepacks" with a Chinese second half shows
six empty boxes in the path at the top and in its title.

openSU draws every text with its own typeface (Cal Sans) and has nothing to take a missing letter from. Workshop items
make it common; a game's own title would show the same. The fix belongs to the toolkit's text (gpu2d): a second typeface
asked for the letters the first one lacks.

## Cause and fix

`gpu2d::Text` shaped every line with the one face it was given, so a letter Cal Sans lacks became its empty box.
Text now takes a list of further faces and asks them for such a letter, the first time one is drawn;
`ui::InterfaceText` gives it the system's own fonts (`gpu2d::fallbackFaces`: Noto Sans and its CJK, Thai, Arabic and other
kin, or what Windows, macOS and Android have). Nothing is bundled, so the package does not grow, and a
system without such a font still shows boxes.

A long Chinese or Japanese title then ran out of its tile, as lines broke only at spaces: `gpu2d::ui::broken` breaks
between their characters too, and is the one breaker, the tiles' own copy being gone.

Shown 2026-12-23 in hidden runs on Fedora: game names in Chinese, Japanese, Korean, Russian and Thai, and
one mixed with English, in Split's list, on Wall's tiles, on a game's page, in the path at the top and in search, all
in a bold cut beside Cal Sans.

Known limits: a character Chinese and Japanese draw differently takes the Japanese form, and a title that mixes
left-to-right and right-to-left writing keeps the order it is stored in.
