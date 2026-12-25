---
id: 563
title: The chosen page in Settings is hard to see in Channels
status: resolved
symptom: after a tap on a page in Settings' list, the row does not look highlighted
state_items: [S048]
tags: [theme, settings, channels]
created: 2026-12-25
updated: 2026-12-25
---

# The chosen page in Settings is hard to see in Channels

Reported 2026-12-25 on the phone, in the light Channels theme: the highlight is there but too faint to notice.

Cause: the theme's `selected` stood at 1.04 to 1 against its ground, and `src/theme/game_colours.cpp:inGameColours`
mixed less of the game's colour into it than into the wash behind it, so the two came out alike.

Fix: stronger tokens in all four themes (Channels Dark had the wash's own colour), and in a game's colours the tab takes ink until it stands apart from the
ground and the wash. `interface_theme_test` asks for that in every shipped theme and over art of any colour.
