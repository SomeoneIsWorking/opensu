---
id: 629
title: The Epic plugin replaces openSU's own Epic support
status: in-progress
created: 2026-12-29
---

# The Epic plugin replaces openSU's own Epic support

Decided 2026-12-29: once the Epic plugin does the job, openSU keeps no Epic support of its own. One Epic, in the plugin
(landed in ff987a93b; downloads without Python are [82](windows-games-on-android.md)).

1. Settings › System › Plugins offers the plugin with Add: downloaded and checked, no folder copied by hand.
2. The plugin does everything the built-in one does. Known to be missing: cloud saves, prerequisite installers, the shared
   install folder, Android.
3. Games installed through the built-in one are taken over where they are: no second download, the same tile with its play
   time, art, collections, settings and saves. openSU offers the plugin when it finds such games.
4. The built-in Epic source, its settings, docs and tests are removed, in the release that offers the plugin and not before.
