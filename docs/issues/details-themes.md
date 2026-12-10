---
id: 33
title: Details page themes: Cover (today) and Steam-style hero and logo
status: open
created: 2026-10-22
updated: 2026-10-22
---

# Details page themes: Cover (today) and Steam-style hero and logo

Status: open, planned.

The player: the details page shows the cover; themes could show the logo and hero as Steam does. Which art each theme uses is still to be settled ("Hero/Cover/Logo TBD").

Decided so far:
- The game details page gets a theme setting. "Cover" is today's page, the default.
- "Hero": the game's hero image fills the top of the page behind its logo, as Steam's library page
  does; the title text shows when there is no logo, and the page falls back to Cover when there is
  no hero.
- Art for it: Steam games from Steam's CDN (`library_hero`, `logo`); other games from SteamGridDB
  when connected (`steamgriddb.md`), chosen with the same per-game picker.
