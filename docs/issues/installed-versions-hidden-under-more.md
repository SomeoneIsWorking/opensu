---
id: 616
title: A game's installed versions are tucked away under More
status: resolved
symptom: the game's page shows one Play button; its other installed versions (a port, another copy) are only under More
state_items: []
tags: [details, versions, ports]
created: 2026-12-29
updated: 2026-12-29
---

# A game's installed versions are tucked away under More

Asked 2026-12-29 from the Mac: every installed version of a game stands on the game's own page, each with its own Play, and none is
under More. More is for the versions that are not installed and for the uninstall options. This replaces the earlier wish to keep that page short by moving them there.

It is also why Country-Box could not be found on Tropical Freeze's page (601).

## Cause and fix

`ui::detailsOf` put every version but the default's on More. The page now has the Play of each installed version and of each one
another openSU streams, and so does the tile's menu; More leads with the Installs of the others and Fan ports. When a stream leads
the page, the Install here is on More as well.

Asked the same day: More holds nothing but the versions that are not installed and the uninstall options. The rest moved: another
version's Update, Play from its host and Copy to this device follow its Play on the page; Match a different game, Choose artwork and
Rename are in Game settings under Name and artwork, Make default and Port of under Versions, Change file, Verify files, Add to
Applications, Copy saves and Sync saves under Files and saves. Over a running game Game settings leaves these out, as it did
before. More is not shown when it would be empty. A category without settings of its own no longer says that every setting is at its
default.

Tests: `game_details`, `details_page_flow`, `library_tools`.

2026-12-31: More holds Hide game as well and is never left out ([675](wrong-page-of-a-rom.md)).
