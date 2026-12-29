---
id: 629
title: The Epic plugin replaces openSU's own Epic support
status: in-progress
created: 2026-12-29
---

# The Epic plugin replaces openSU's own Epic support

Decided 2026-12-29: once the Epic plugin does the job, openSU keeps no Epic support of its own. One Epic, in the plugin
(landed in ff987a93b; downloads without Python are [82](windows-games-on-android.md)).

1. Settings › System › Plugins offers the plugin with Add: downloaded and checked, no folder copied by hand. Built 2026-12-29 (`src/catalogue/`,
   [the design](../design/plugin-programs.md#opensus-repository)); the repository `opensu-plugins` is not made yet.
2. The plugin does everything the built-in one does. Known to be missing: cloud saves, prerequisite installers, the shared
   install folder, Android.
3. Games installed through the built-in one are taken over where they are: no second download, the same tile with its play
   time, art, collections, settings and saves. openSU offers the plugin when it finds such games.
4. The built-in Epic source, its settings, docs and tests are removed, in the release that offers the plugin and not before.

## What the built-in one does that the plugin does not

Read from the code on 2026-12-29:

- [ ] Cloud saves of an installed game, both ways (`save_sync::EpicCloud`); the contract's `saves` is not built either.
- [ ] Installs into the folder the player chose for the store, or for all (`settings::InstallFolders`), and
  `~/Games` or legendary's own setting without one; the plugin has a folder of its own.
- [ ] Games legendary has installed, in its `installed.json`; the plugin sees only its own.
- [ ] Achievements (`library::epic::askAchievements`).
- [ ] A copy from another openSU taken over without a download (`legendary import`), and giving one.
- [ ] The sign-in copied from Heroic or from another openSU; with the plugin the player signs in once on Epic's page.
- [ ] umu's fixes by Epic's name of the game (`umu_database`, store `egs`), which go by the source.
- [ ] A store of its own in openSU: the Epic icon, the badge in the top bar, a card in the setup wizard and on Library's Add
  page.
- [ ] Windows: openSU starts no program plugin there (`launch::Conversation` has no Windows half), and legendary works.
- [ ] macOS: the plugin builds for it, and is not tried there.

The prerequisites a game names are missing from both: openSU does nothing about them today. Android has neither Epic.

## How the games stay the same games

A game is known by its id, `epic:<Epic's name>`, and what openSU keeps goes by it or by the source's key: play time,
favourites and collections, art, settings, and the Wine prefix. So the plugin's source takes the key `epic` and its games
the same ids, and nothing has to be moved.
