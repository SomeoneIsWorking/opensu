# Integrations as plugins, and Android apps as a plugin

Asked 2026-12-03 (device not stated): "add new plan for plugins, we can make existing integrations
as plugin, and I wanna add android support as a plugin, Android support mainly came to me as an
idea to add YouTube for example that can also be used via controller so I guess Android's YouTube
fits here"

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
