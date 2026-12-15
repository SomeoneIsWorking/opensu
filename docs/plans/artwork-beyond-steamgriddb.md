---
id: 285
title: Artwork from sources other than SteamGridDB
status: planned
created: 2026-12-15
---

# Artwork from sources other than SteamGridDB

Requested 2026-12-15 (Fedora): SteamGridDB removed some games after DMCA notices. The PC port of
Tears of the Kingdom is the example: it has no art there. openSU needs other places to get art from.
The player proposes searching Google Images through openSU's built-in browser and picking a picture
from there.

## Today

Covers come from the store, then SteamGridDB (`docs/issues/steamgriddb.md`, S043). Choose
artwork lists only SteamGridDB's results, so a title SteamGridDB has removed has nothing to pick.

## Design

- Choose artwork has a Search the web button above its covers, for every game, SteamGridDB
  connected or not. It opens openSU's browser on Google Images for "<title> cover"
  (`https://www.google.com/search?tbm=isch&q=…`), over the picker.
- The browser runs in picking mode (`opensu-browser --pick-image`): any picture's context menu has
  Use as cover, and the bar has Use this image, which works while the page is a picture itself.
  Either prints the picture's address and ends the browser. Only an http or https picture can be
  picked: Google's own small previews are inline `data:` pictures, so the player opens one first.
- openSU keeps the picked address through the same path as a SteamGridDB pick:
  `CoverSource::chooseImage` downloads it whole on the worker, refuses anything that does not
  decode as a picture, and keeps it as the game's chosen cover (`CoverOverrides`). For a game on a
  paired openSU, the address goes to the host (`CoverPick.url`), which downloads and keeps it the
  same way. The picker closes, and the cover changes on the shelf, as with any pick.
- The browser can be driven by pad, touch and keyboard. Touch and keyboard reach its window
  directly. While it is open, the pad goes to it as keys (`app::BrowserPad`): the d-pad and the
  left stick are the arrow keys, A is Enter, X is the context menu key, B goes back a page, and
  Start closes the browser. Spatial navigation is on, so the arrows move between links and
  pictures, and the context menu key opens Use as cover on the focused picture.
