# openSU plugin SDK

A plugin is a program that answers JSON lines on stdin and stdout. The design is in
[plugin-programs.md](../../docs/design/plugin-programs.md). On Linux and macOS openSU runs the ones in
`plugins/` in its data folder (`~/.local/share/opensu/plugins/` on Linux), each in a folder with its `plugin.json`,
once the player turns them on in Settings > Plugins.

- `contract.schema.json`: every line and result, version 1. It is the contract; the rest follows it.
- `plugin.hpp`, `plugin.cpp`: the C++20 library (needs nlohmann/json). Any other language works too.
- `example/`: a plugin with two games, showing progress, cancelling and both kinds of question. The build puts it
  together with its `plugin.json` in `sdk/plugin/example` of the build folder.

Check any plugin, without changing anything:

    uv run --frozen python -m tools.plugin_check -- PROGRAM ARGS...

openSU runs the plugin anew for each thing it asks, so a plugin keeps what it knows on disk and answers while
another run of it installs. It has to write a line (progress will do) at least every 60 seconds.

With `--install GAME` (and `--file PATH` for a file it asks for) that game is installed, cancelled once,
and removed again.

In the contract now: `library`, `install`, `resume`, `place`, `launch`, `account`, `share_account`, `claim`,
`achievements` and `cloud_saves`. `saves`, `space` and `settings` are designed, not in it yet. The checker tries `library`,
`install` and `launch`; the others need an account.
