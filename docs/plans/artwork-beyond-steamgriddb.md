---
id: 285
title: Artwork from sources other than SteamGridDB
status: done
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
- The browser can be driven by pad, touch and keyboard. The window's mouse, touch and keys reach
  it through the stage as they reach a game there. While it is open, the pad is its mouse and a
  few keys (`app::BrowserPad`): the d-pad and the left stick move the pointer, faster the longer
  they are held, A clicks, X right-clicks (a picture's menu, with Use as cover), B goes back a page
  (Alt+Left), L1 and R1 are Page Up and Page Down, and Start closes the browser. The stage's
  picture does not show its pointer, so openSU draws an arrow where the pad points, from the first
  move or click until the window's own pointer moves.
- Arrow keys and spatial navigation were tried first and dropped: Google Images has no focusable
  pictures, so the arrows moved nothing and the context menu key opened the page's menu.

## Progress

- 2026-12-15 (Fedora, a nested stage): by pad, A on Search the web opened Google Images for
  "Super Metroid cover" over the picker; the d-pad moved the drawn arrow onto a picture, X opened
  its menu with Use as cover, and A on it kept the picture, which the details page then showed.
  A mouse right-click on a picture shows the same menu.
- 2026-12-15 (Fedora, a nested stage, a local page of pictures): by touch, a long press on a
  picture opened its Use as cover menu and a tap on it kept the picture; by keyboard, Tab reached
  a picture's link, Enter opened the picture and Enter again kept it. Both showed on the details
  page. The lift that ends a long press is eaten in the page, so it no longer follows the link
  under the finger; a later tap still does.
- Not done: Google itself by touch and keyboard. Google answered this machine's repeated test
  searches with its "unusual traffic" check, which hits the whole home network, so no automated
  traffic goes to Google from it (decided 2026-12-16); the local page of pictures stands in.
