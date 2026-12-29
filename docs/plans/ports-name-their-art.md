---
id: 612
title: A port or an own game says which art openSU shows
status: in-progress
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

## Keys

The table is in [stores.md](../guide/stores.md), beside the keys of 601.

- `X-OpenSU-BoxArt`: `<system>/<title>`, `steam/<app id>[/<title>]` or `steamgriddb/<game id>[/<title>]`, split at the first
  two slashes only, so a title may hold one. The two store forms give the cover, wide picture and logo. The title says which
  game the port is; without it the entry names art and joins nothing.
- `X-OpenSU-Games`: the same three forms for each game, the title required. An item without one is left out with a warning in
  the log.
- `X-OpenSU-Cover`, `X-OpenSU-Wide`, `X-OpenSU-Logo`: the package's own files. A file that is not there is passed over with a
  warning.
- Without the player's SteamGridDB key a `steamgriddb` cover cannot be fetched: box art found by the title stands in until
  there is a key, and there is no wide picture or logo. `steam` needs no key.

`library::namedArt` reads the forms, `folder::desktopEntry` and `bundleEntry` the keys; `artwork::ArtworkFetcher`,
`steamGridDbGameOf` and `wideArtApp` fetch by them.

Shown so far by tests against stand-in servers; no port states the new forms yet.
