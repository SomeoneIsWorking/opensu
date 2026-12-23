---
id: 33
title: Details page themes: Cover (today) and Steam-style hero and logo
status: resolved
created: 2026-10-22
updated: 2026-12-23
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

## Built (2026-12-23)

Settings › Appearance › Wide picture on a game's page (`heroPages`), off by default: the wide
picture runs across the top with the logo on it, or the title where there is no logo; a game without
the picture, and a narrow page, keep the cover. The art comes from the same sources as the shelf's
wide tiles. `game_details` and `settings_controller` cover the choice.

## The page looked at (2026-12-23)

A hidden run with a wide picture showed the page whole: picture, logo, facts and actions. The
picture ended in a hard edge at its foot and the badge touched the logo. The foot now fades strip by
strip into the ground's own colour behind it, and the badge has a gap above (`ui::WideBackdrop`,
`app::DetailsScreen`).

The class was called `PictureHeader`, as another in `picture_header.hpp` is: two definitions of one
name in one program. This one is `WideBackdrop`.

## Shown (2026-12-23)

The page with the setting on, seen again: the picture fades into the ground with no edge, the logo
and facts stand on it, and with the setting off the cover page is as before.
