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
2. The plugin does everything the built-in one does, by the list below.
3. Games installed through the built-in one are taken over where they are: no second download, the same tile with its play
   time, art, collections, settings and saves. openSU offers the plugin at its start to a player
   whose Epic was on before (`ShellApp::offerEpicPlugin`). Written.
4. The built-in Epic source, its settings, docs and tests are removed, in the release that offers the plugin and not before,
   and not before every system that has Epic now has a plugin package that starts (decided 2026-12-29).
   Written as the last commit of `wt/epic-get`, never compiled or run; the steps before it land without it.

## The order it lands in

Each step is built, passes its focused tests and is looked at once in a hidden openSU before the next. All of it is written on
`wt/epic-get` and none of it was built, but for the first step (its last test fix was not run again).

1. Claim ([569](claim-epic-giveaways.md)): `giveaways`, `plugin_accounts`, `epic_plugin`.
2. Add in Settings › System › Plugins, and the probe that opens Giveaways: `plugin_settings`, `settings_controller`,
   `themes_controller`, `theme_catalogue`.
3. What the plugin lacked beside the built-in one, and openSU using its cloud saves and achievements: `epic_plugin`,
   `plugin_accounts`, `program_plugins`, `plugin_installs`.
4. Program plugins on Windows and the plugin's build there: `command`, `polkit`, `friends_service` and `program_plugins` here,
   as the child behind every conversation was split in two; then the `windows` job of `ci.yml` (`win32_launch`, `program_plugins`, `epic_plugin`,
   `plugin_accounts`).
5. The packages: `tools.package appimage plugins` here, the `windows` and `macos` jobs of `ci.yml` for theirs. Each greets the
   packed plugin and gets its answer, which is what "a package that starts" means here.
6. Saves that no first use loses: `gog_cloud`, `epic_cloud`, `epic_plugin`, `plugin_accounts`. Before anyone's real saves are used.
7. `opensu-plugins` is published with the packages for `linux-x86_64`, `windows-x86_64` and `macos-arm64`, signed.
8. The user signs in with a real account and takes one game through an install, a start and cloud saves both ways, one whose
   saves do not matter. No agent does it.
9. The removal, the last commit of the branch, in the release that offers the plugin. It stays unmerged until 5 has passed for
   Windows and macOS and 7 is done.

## What the built-in one does that the plugin does not

Read from the code on 2026-12-29. "Written" is code that was not built, tested or tried yet.

- [ ] Cloud saves of an installed game, both ways. Written (`cloud_saves`, `app::PluginCloud`), its sets named as legendary names
  them, so openSU's record of what was synced goes on. Real Epic cloud saves have not been written to: every check is
  against a made-up Epic. No save is lost by a first use (`save_sync::StoreCloud`): two sides that never met are asked about, the save
  folder is backed up before the cloud's replace it, the cloud's set is copied here before the first upload over it, and nothing
  is replaced without that copy. Written.
- [ ] Installs into the folder the player chose for the store, or for all (`settings::InstallFolders`). Written (`place`).
- [ ] Games legendary has installed, taken over from its `installed.json` with their add-ons. Written.
- [ ] A game's add-ons. Written.
- [ ] A stopped install going on, and one called off cleaned up. Written (`resume`).
- [ ] Achievements. Written.
- [ ] A copy from another openSU taken over without a download, and giving one. Written (`place`).
- [ ] The sign-in copied from Heroic or legendary, or from another openSU. Written in the plugin (`share_account`).
- [ ] umu's fixes by Epic's name of the game (`umu_database`, store `egs`), which go by the source. Written.
- [ ] A store of its own in openSU: the Epic icon, the badge in the top bar, a card in the setup wizard and on Library's Add
  page. Written: the plugin's games are `Source::Epic`'s, and adding Epic gets the plugin.
- [ ] Epic games given to paired openSUs, installed from them, and the sign-in shared with them. Written.
- [ ] Windows: openSU starts program plugins there (`launch::Conversation` over a Job Object), and the plugin builds there, finds
  legendary's and Heroic's things and knows the player's own save folders (`own_folders_win32.cpp`). Its package is
  `opensu-plugin-epic-<version>-windows-x86_64.zip`, made and started once by `tools.package windows`. Written.
- [ ] macOS: the plugin builds for it; its package (`macos-arm64`, with the dylibs it links) is made and started once by
  `tools.package macos`. Its sign-in needs the player's own browser with the sign-in extension, on Windows too. Written, not
  tried there.

Missing from both: the prerequisites a game names. Android has neither Epic. The plugin always brings a game's optional
parts, and takes no part in the cloud saves of a Mac build. A folder set in Legendary's own `install_dir` is not followed for new
installs: they go to `~/Games` or the folder set in openSU.

## How the games stay the same games

A game is known by its id, `epic:<Epic's name>`, and what openSU keeps goes by it or by the source's key: play time,
favourites and collections, art, settings, and the Wine prefix. So the plugin's source takes the key `epic` and its games
the same ids, and nothing has to be moved.
