# Plugins

Plugins are an integration, off until added from Library's Add page
([stores.md](stores.md#integrations)). There are two kinds, both listed in Settings › System › Plugins.

**Lua plugins** run in a sandbox: no file access beyond the paths a plugin's `plugin.json` declares, no
network beyond its declared HTTPS hosts, no processes, and limits on memory and run time. A plugin that
keeps failing is stopped; openSU carries on.

**Program plugins** (Linux, macOS and Windows) are programs that add games to the library: openSU lists them beside
the stores, installs, starts and uninstalls them, and shows what a plugin asks for on the way, such as a
file of your own. A program plugin runs with your full rights and is not in a sandbox, so turn on only one
you trust.

- **Bundled**: *Eden play time* shows the play time Eden recorded on each Switch game's details
  page. It finds a game by the `[0100…]` program ID in its file name, or by its title in Eden's
  game list. Turn it off in Settings › System › Plugins.
- **From openSU's plugins**: Settings › System › Plugins lists them under More plugins. Add downloads one, checks it and
  asks before it is turned on; Update and Remove are on the same page. Removing a plugin leaves its games and what it keeps
  on the disk.
- **Your own**: put a plugin's folder (`plugin.json` with `main.lua` or its program) in
  `~/.local/share/opensu/plugins/` and start openSU again. It starts off; turning it on in Settings › System › Plugins
  shows what it can use before it runs.
- When a program plugin fails, Settings › System › Plugins says why, and what it wrote is in
  `~/.local/state/opensu/plugins/`.

How to write one: [docs/design/lua-plugins.md](../design/lua-plugins.md) for Lua,
[sdk/plugin](../../sdk/plugin/README.md) for programs.
