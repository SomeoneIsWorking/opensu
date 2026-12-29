---
id: 640
title: One list of filters for the shelf and the folders, easy to find
status: in-progress
created: 2026-12-29
---

# One list of filters for the shelf and the folders, easy to find

Asked for 2026-12-29 on the Mac (issue 639): a folder of the games installed on this device, without those streamed from another; then
wider, that whatever can be filtered by can also fill a folder. The user did not know the shelf has filters.

## Today

- The panel behind Select or Tab narrows the shelf by "Installed games only", the source and hidden games (`app::ShelfOptions`,
  `library::ViewOptions`). "Installed games only" also shows games that are installed on another device alone.
- A folder fills itself by one rule: favourites, one store tag, or, with issue 639's first part, installed on this device.
- The prompt that opens the panel says "Layout".

## Design

`library::GameFilter` is the one owner of what can be filtered by. It has one value for each of these, all of which have to hold:

| Filter | Values |
|---|---|
| Where | Anywhere, Installed on this device, On another device, Not installed |
| Store or console | All, or one store, console or device, as the source filter lists them now |
| Tag | Any, or one of the store tags the library carries, the most carried first |
| Favourites only | on or off |
| Hidden games | Left out, or shown alone; for the shelf only |

- "On another device" is a game a paired openSU has installed and this device has not. "Not installed" is on no device.
- Where and the store have to hold for the same version of a game: a game installed here from Steam and owned on GOG is not "GOG, installed
  on this device". Tags and favourites belong to the title.
- The shelf's filter and a folder's rule are both a `GameFilter`, spelt one way in the settings file. Saved folders and filters keep
  working: `favourite`, `installed` and `tag:<id>` are such spellings already, and the old "Installed games only" becomes "Installed on this
  device".

### On screen

- The prompt says Filter, the panel is called "Filter and layout", and the filters come first in it.
- Under them, once one is set: "Make a folder of these", which asks for a name (the filters' own words are suggested) and makes the folder,
  and "Clear filters".
- While the shelf is narrowed, the page says by what ("Installed on this device · Steam"), in every interface style.
- Add to library's "New automatic folder" opens a page with the same filter rows, how many games they hold now, and "Make the folder". The
  list of tags that page was is the Tag row's list.
- A folder that fills itself has "Change what fills it" in its menu, which opens the same page. Games put in or taken out by hand stay so.
- Settings › Library shows the same rows from the same owner, or none of them.

## Built 2026-12-29, the panel seen in a hidden run

All of the above is written on branch `filters` and has not been compiled or run. Choices made while writing it:

- A store's filter also takes the copies of that store on a paired device, or "On another device · Steam" could hold nothing. Choosing a
  paired device by name works too; before, it matched no game.
- A folder is made of the shelf's filters without the hidden ones, so "Make a folder of these" is not offered with Hidden games only on.
- Making a folder of filters that fill one already opens that one.
- Changing what fills a folder is kept by its button, not at each step, so backing out changes nothing.
- The shelf's filter and a folder's rule apply together inside a folder: a copy the shelf leaves out does not count for the folder.
- The filters are one crumb of the trail, which iiSU's tiles, Wall and Split already show. Showcase, which showed no
  trail, says it at the far end of its first line's title.
- X, which shows the shelf flat, was still named Layout and sort among the shortcuts; it is Flat view now.
- Files keep the filter under `filter`; `installedOnly` and `source` are read from older ones. The row ids stay, so pins in Quick settings do.

## Checks

- Tests of `GameFilter` on a small library: each value, two together on one version, a streamed game, the old spellings.
- In the running product: the folder of installed games holds no streamed game; a filter set in the panel makes a folder with the same games.
