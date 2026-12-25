# Program plugins

Status: design of 2026-12-25 for plan 211. Steps 1 and 2 of the order below are built, in `sdk/plugin/`,
`tools/plugin_check/` and `src/library/source.hpp`; openSU loads no program plugin yet. The recomp plugin (550) is its first new user.

## What a plugin is

A plugin is a program of its own that openSU starts and talks to in JSON lines, plus a `plugin.json` that
says what it offers. fumarole, legendary and gogdl already work beside openSU this way, each wired by
hand; this is the one contract in their place.

Why a program, and neither a built-in module nor a shared library:

- a crash or a hang ends the plugin, not openSU or the running game;
- no C++ ABI to keep stable; a plugin is written in any language, with a small C++ library for ours;
- it is useful without openSU, from a terminal or in another launcher;
- its licence is its own, since nothing is linked.

What it costs: a plugin never draws and never runs per frame. It says what there is, openSU shows it.
Lua plugins (`lua-plugins.md`) stay for small sandboxed readers, in the same Settings page.

## Contract, version 1

One process per plugin, started when first needed and ended when idle. Requests on its stdin and answers
on its stdout are one JSON object a line with an `id`; stderr is its log. A long request sends `progress`
lines before its `result` or `error`, and `cancel` ends it. `hello` comes first: openSU names the contract
versions it speaks, the plugin answers with one. Unknown fields are ignored, unknown requests answered
with an error. `sdk/plugin/contract.schema.json` states what is settled; the table is the whole aim.

| Capability | Requests |
| --- | --- |
| `library` | `list`: games, installed or not, with a stable id, title, art addresses, sizes, the game it is a version of |
| `install` | `plan` (size, files wanted, choices), `install`, `update`, `verify`, `uninstall` |
| `launch` | `launch`: program, arguments, folder and environment. openSU starts it, so the Game Mode session, controllers, closing and play time work as for any game |
| `account` | `status`, `sign_in` (address or code to show), `sign_out` |
| `saves` | `saves`: where a game keeps them. openSU makes the backups |
| `space` | `space`: files no longer needed, with their sizes and why. openSU asks the player and moves them to the trash |
| `settings` | `settings`: typed rows, and `set` |

A plugin may answer any request with a `question` (text and choices, or a file wanted with its kinds and
hashes). openSU asks the player, or finds the file in the library, and sends the answer.

## Manifest

`id`, `name`, `version`, `contract`, `program` per system, `capabilities`, `needs`, and `access` in words
the player reads (sites it contacts, folders it uses). `needs` holds groups of plugin ids of which one is
enough, so a sign-in can come from the browser plugin or from a launcher already signed in.

## Trust

A program plugin runs with the player's rights: unlike Lua it is not sandboxed, and `access` is a
statement, not a barrier. The consent page says so. Plugins openSU lists are pinned by SHA-256 and offered
as downloads; one the player adds from a file or address starts off until they turn it on. A plugin never
gets openSU's stored secrets or its control token, and keeps its own sign-in.

## In openSU

- `Source` is an enum that code branches on by store. It becomes a descriptor (key, label, icon,
  capabilities) first, in commits of its own; `Source::Plugin` beside the branches would be a second way.
- `src/plugin/program/` owns the process, the lines, versions and time limits. One `library::Provider`
  and one install job speak the contract for every plugin.
- Settings › Plugins lists Lua and program plugins together.

## Order

1. The contract as a JSON schema, a C++ library for plugins, and a checker (`tools`) that runs any plugin
   through it. A small example plugin with known games is the test's ground truth.
2. `Source` as a descriptor.
3. `library`, `install`, `launch` and questions in openSU, shown with the example plugin.
4. The recomp plugin (550) on it, which adds `space` and `saves`.
5. GOG, then Epic, moved behind it with their old code removed in the same change. fumarole last: it also
   has friends, Workshop and cloud, which need capabilities of their own.
6. Plugins that need plugins, and installing them on demand.

## Open

- Android: a downloaded program cannot simply be started from app storage there. To be checked against how
  openSU's Wine download starts before step 3 is called done on Android.
- iOS cannot start other programs, so program plugins do not exist there.
- The Android-apps plugin (211) and its runtime are not covered yet.
