# Integrations as plugins, and Android apps as a plugin

Asked 2026-12-03 (device not stated): a plan for plugins: existing integrations
become plugins, and Android support becomes one too, the idea being
apps such as YouTube usable with a controller, so Android's YouTube
belongs here

## To build

- The existing integrations (Steam, Epic, GOG, LAN, the other library sources and launchers) are
  plugins on the plugin system (`docs/design/lua-plugins.md`, `src/plugin/`), listed and turned
  on or off in Settings › Plugins, instead of a separate list of integrations.
- An Android plugin: Android apps run here and show in the library like games, started and
  closed like one. The first one is YouTube, the Android app because it is made for a controller.
- What the plugin API lacks for either (a store that installs and launches, a runner that is not
  an emulator) is added to the API, not worked around inside the shell.

## Open

- Which Android runtime the plugin drives on Linux (Waydroid, an emulator image) and on the
  Ally, and that no runtime ships inside Painted Wall (downloads only).
- Which integrations move first, and whether a built-in integration's speed or access needs
  native code behind the plugin.

## Status

Not started.
