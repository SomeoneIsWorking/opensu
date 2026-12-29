---
id: 211
title: Integrations as plugins, and Android apps as a plugin
status: in-progress
created: 2026-12-03
---

# Integrations as plugins, and Android apps as a plugin

Asked 2026-12-03 (device not stated): a plan for plugins: the existing integrations as plugins, and Android support as one, first for an Android YouTube usable with a controller

Then, the same day: "I don't think Lua will work here or maybe I'm wrong, I was thinking like C++
libraries as plugins"

Then, 2026-12-06 (device not stated), after the iOS answer: iOS can be dropped, or a few things
bundled in it. Wanted: a plugin system with dependencies and prompts; adding the Epic library, for
example, asks "Epic plugin is not installed, would you like to install", then signing in through a
browser asks for the browser plugin, and a cookie import plugin for players who want to bring their
browser's cookies and keep an existing login. Asked for an opinion on it.

## To build

- One C++ plugin interface (a library source, a store that installs, a runner, its settings
  page), and the existing integrations (Steam, Epic, GOG, LAN, the other library sources and
  launchers) rewritten as C++ plugins behind it, listed and turned on or off in Settings ›
  Plugins instead of a separate list of integrations. Lua plugins (`docs/design/lua-plugins.md`)
  stay for small sandboxed ones a user adds.
- An Android plugin: Android apps run here and show in the library like games, started and
  closed like one. The first one is YouTube, the Android app because it is made for a controller.
- Plugins that depend on plugins, installed on demand: an action that needs a plugin not
  installed asks to install it ("Epic plugin is not installed, would you like to install"), and
  the plugins it needs come with it. Sign-in through the browser asks for the browser plugin;
  importing another browser's cookies to keep an existing login asks for the cookie import plugin.
  The player, the same day: a browser is not strictly needed for Epic, since the player may already be signed in through Epic Games Launcher, Legendary or Heroic, whose login can be copied. So a store's sign-in is one of several ways, each its own plugin: copying the
  login from a launcher already signed in (Epic Games Launcher, Legendary, Heroic), or the browser.
  A plugin needs one of a set, not each of them, and the prompt offers what is found here first.
  A copied login is copied only after the player says yes, kept in the secret store with
  openSU's other secrets, and never logged (agreed 2026-12-06: agreed).
- iOS: dropped, or a build that bundles a few plugins inside the signed app (undecided).
- What the plugin API lacks for either (a store that installs and launches, a runner that is not
  an emulator) is added to the API, not worked around inside the shell.

## Open

- Which Android runtime the plugin drives on Linux (Waydroid, an emulator image) and on the
  Ally, and that no runtime ships inside openSU (downloads only).
- Decided 2026-12-25 (see Status); the earlier question was whether C++ plugins are built into openSU (one binary, each plugin a module it can turn
  off) or loaded as shared libraries at run time; the second needs a stable C ABI, one build per
  platform, and on iOS only what ships inside the signed app loads: a plugin there is a framework
  bundled at build time, as RetroArch bundles its cores, never one downloaded later. The player
  asked, 2026-12-06: how RetroArch handles cores on iOS, if C++ plugins cannot work there
- Which integrations move first, and whether a built-in integration's speed or access needs
  native code behind the plugin.

Then, 2026-12-03: plugins are undecided for now; the Lua parts can go since nothing uses them, or
Lua can stay for the work it suits. Lua stays: the bundled
`eden-playtime` plugin (`assets/plugins/`) reports Eden's Switch play time through it.

## Status

Taken up again 2026-12-25. Neither built-in modules nor shared libraries: a plugin is a separate program
speaking JSON, as the player suggested for recomps with legendary and fumarole as the examples. The design
and the order of work are in `docs/design/plugin-programs.md`. Step 1 is built: the contract, the C++
library, an example plugin and the checker, which finds each of 14 faults put into a plugin. Step 2, `Source` as a
descriptor, and step 3 are built: on Linux and macOS openSU lists, installs, starts, updates and uninstalls the
games of a program plugin the player adds, asks what the plugin asks, and lists it in Settings › Plugins. Not on
Windows (no conversation with a child there) or Android (see the design's Open). A plugin can
have an account: openSU opens the page it signs in on and offers the sign-in in Settings › System › Plugins and Library's Add.
The Epic plugin (`plugins/epic`, 82) signs in, lists the account's games and installs, updates, starts and uninstalls
them, shown with a made-up Epic only, no game started. Left: a real account, Epic's cloud saves, openSU's own Epic
(Legendary) removed for it, GOG and fumarole behind the contract, plugins offered as downloads, and plugins that bring other plugins.

Priority, 2026-12-25: the plugin SDK comes before the recomp plugin (`recomplauncher-plugin.md`, 550),
which is built on it.
