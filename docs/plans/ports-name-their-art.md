---
id: 612
title: A port or an own game says which art openSU shows
status: planned
created: 2026-12-29
---

# A port or an own game says which art openSU shows

Asked for on 2026-12-29, after COGBox's picture in openSU was found to look bad; there is no artist to draw one.

1. A port says which game's art stands for it, by its SteamGridDB game for example, and that covers every picture openSU
   shows: cover, wide picture, logo and icon. `X-OpenSU-BoxArt` names box art alone today. A collection such as COGBox names
   one for itself and one for each game its `X-OpenSU-Games` lists.
2. Games that are nobody else's title (Nebula Reset, Fantastic Quest and the other own ones) have no art in openSU at all.
   They ship their own picture files and name them in the `.desktop` entry.
3. Own files win over a named game, a named game over a search by title. A picture chosen in Choose artwork wins over all.
4. It extends the keys there are ([601](../issues/ports-stay-apart-from-their-game.md)) and stays in the `.desktop` entry
   (`Info.plist` on the Mac).

It is built with the fan port merge (601), after 608 to 611.

## Keys

- `X-OpenSU-BoxArt` also takes `steamgriddb/<game id>` and `steam/<app id>` beside `<system>/<title>`; those two give the
  cover, wide picture and logo. Each game in `X-OpenSU-Games` takes the same three forms.
- `X-OpenSU-Cover`, `X-OpenSU-Wide` and `X-OpenSU-Logo` name the package's own files, absolute or relative to the program's
  folder (an app's Resources on the Mac). The icon stays `Icon`.
- Sizes asked of a package: cover 1200x1800, wide picture 3840x1240 with no title in it, logo a trimmed transparent PNG
  about 1280 wide, icon 512x512 or more.
