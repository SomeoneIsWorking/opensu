# Integrations as plugins, and Android apps as a plugin

Asked 2026-12-03 (device not stated): "add new plan for plugins, we can make existing integrations
as plugin, and I wanna add android support as a plugin, Android support mainly came to me as an
idea to add YouTube for example that can also be used via controller so I guess Android's YouTube
fits here"

Then, the same day: "I don't think Lua will work here or maybe I'm wrong, I was thinking like C++
libraries as plugins"

## To build

- One C++ plugin interface (a library source, a store that installs, a runner, its settings
  page), and the existing integrations (Steam, Epic, GOG, LAN, the other library sources and
  launchers) rewritten as C++ plugins behind it, listed and turned on or off in Settings ›
  Plugins instead of a separate list of integrations. Lua plugins (`docs/design/lua-plugins.md`)
  stay for small sandboxed ones a user adds.
- An Android plugin: Android apps run here and show in the library like games, started and
  closed like one. The first one is YouTube, the Android app because it is made for a controller.
- What the plugin API lacks for either (a store that installs and launches, a runner that is not
  an emulator) is added to the API, not worked around inside the shell.

## Open

- Which Android runtime the plugin drives on Linux (Waydroid, an emulator image) and on the
  Ally, and that no runtime ships inside Painted Wall (downloads only).
- Whether C++ plugins are built into Painted Wall (one binary, each plugin a module it can turn
  off) or loaded as shared libraries at run time; the second needs a stable C ABI, one build per
  platform, and does not load on iOS.
- Which integrations move first, and whether a built-in integration's speed or access needs
  native code behind the plugin.

Then, 2026-12-03: "I'm not sure about the plugins for now, you can remove the Lua things since
nothing uses it or we can keep Lua for Lua appropriate operations". Lua stays: the bundled
`eden-playtime` plugin (`assets/plugins/`) reports Eden's Switch play time through it.

## Status

On hold until the user decides on plugins.
