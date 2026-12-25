# openSU plugin SDK

A plugin is a program that answers JSON lines on stdin and stdout. The design is in
[plugin-programs.md](../../docs/design/plugin-programs.md); openSU does not load plugins yet.

- `contract.schema.json`: every line and result, version 1. It is the contract; the rest follows it.
- `plugin.hpp`, `plugin.cpp`: the C++20 library (needs nlohmann/json). Any other language works too.
- `example/`: a plugin with two games, showing progress, cancelling and both kinds of question.

Check any plugin, without changing anything:

    uv run --frozen python -m tools.plugin_check -- PROGRAM ARGS...

With `--install GAME` (and `--file PATH` for a file it asks for) that game is installed, cancelled once,
and removed again.

Covered now: `library`, `install` and `launch`. `account`, `saves`, `space` and `settings` are designed,
not in the contract yet.
