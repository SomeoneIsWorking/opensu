# Program plugins

Status: design of 2026-12-25 for plan 211. Steps 1 to 3 of the order below are built: openSU lists, installs,
starts, updates and uninstalls the games of a program plugin the player adds. The recomp plugin (550) is
its first new user, shown so far with a made-up recomp. The Epic plugin (`plugins/epic/`) signs in, lists,
installs and starts its games, and takes the player to the order of a giveaway (569).

## What a plugin is

A plugin is a program of its own that openSU starts and talks to in JSON lines, plus a `plugin.json` that
says what it offers. fumarole and gogdl work beside openSU this way, each wired by
hand; this is the one contract for all others.

Why a program, and neither a built-in module nor a shared library:

- a crash or a hang ends the plugin, not openSU or the running game;
- no C++ ABI to keep stable; a plugin is written in any language, with a small C++ library for ours;
- it is useful without openSU, from a terminal or in another launcher;
- its licence is its own, since nothing is linked.

What it costs: a plugin never draws and never runs per frame. It says what there is, openSU shows it.
Lua plugins (`lua-plugins.md`) stay for small sandboxed readers, in the same Settings page.

## Contract, version 1

openSU runs the plugin's program for each thing it asks: `hello`, the request, then its stdin closes and it
ends. So a long install holds up neither a listing nor a start, and a plugin that hangs takes only that one
request with it. It also means that several runs of a plugin can be at work at once, and that what one run
installs has to be on disk for the next. Requests on its stdin and answers on its stdout are one JSON object
a line with an `id`; stderr goes to its log, `plugins/<id>.log` in openSU's state folder. A long request sends `progress`
lines before its `result` or `error`, and `cancel` ends it. A plugin that writes nothing for 60 s, or does not end
a cancelled request in 10 s, is ended; the time the player takes over a question does not count. `hello` comes first: openSU names the contract
versions it speaks, the plugin answers with one. Unknown fields are ignored, unknown requests answered
with an error. A `list` says with `again_after` when it is worth reading again, for updates and new games: openSU
reads it again then, after six hours when it does not say, and after ten minutes when it failed. `sdk/plugin/contract.schema.json` states what is settled; the table is the whole aim.

| Capability | Requests |
| --- | --- |
| `library` | `list`: games, installed or not, with a stable id, title, art addresses, sizes, the game it is a version of |
| `install` | `plan` (size, files wanted, choices), `install`, `update`, `verify`, `uninstall` |
| `resume` | An `install` that was stopped goes on where it was, so openSU can pause it; `discard` deletes what one brought |
| `place` | `install` takes `into`, the folder the player chose for the store's games, or `copy`, a copy of the game that is on the disk already and stays where it is |
| `launch` | `launch`: program, arguments, folder and environment. openSU starts it, so the Game Mode session, controllers, closing and play time work as for any game |
| `account` | `sign_in`, which asks for its page with a question, and `sign_out` |
| `share_account` | `share_sign_in`: a code that signs another openSU in to the same account once, which its `sign_in` takes as `code` |
| `achievements` | `achievements`: a game's, with what the player has unlocked |
| `cloud_saves` | `cloud_look`, `cloud_take`, `cloud_copy`, `cloud_give`: where a game keeps its saves and what the store's cloud holds, either side put in the other's place, and the cloud's saves copied to a folder openSU names. openSU decides which is newer, asks when both changed, and keeps what is replaced. A `cloud_give` names what openSU saw in the cloud and fails when other saves came since. A game whose saves the cloud keeps says `cloud_saves` |
| `claim` | `claim`: one of the store's giveaways, by the store's id. The player orders it on the store's page, asked for with a question; the plugin says whether they own it then |
| `saves` | `saves`: where a game keeps them. openSU makes the backups |
| `space` | `space`: files no longer needed, with their sizes and why. openSU asks the player and moves them to the trash |
| `settings` | `settings`: typed rows, and `set` |

A plugin may answer any request with a `question` (text and choices, a file wanted with its kinds and hashes, or a
page to go through). openSU asks the player, or finds the file in the library, and sends the answer. A file with
known hashes is looked for among the ROM files as they lie on disk, not inside archives. One of a named `game` is
answered with the library's copies of that game, one each time it is asked, and then the player is asked; the
plugin checks what it gets and asks again with what was wrong. Leaving a question stops the request.

A `page` opens in openSU's browser and is over at the first address that begins with its `end`; that address, or
the page's text, is the answer. It is how a sign-in works: the plugin names the store's page, the player signs in on
it, and the plugin makes its sign-in from the code the page ends with. openSU keeps none of it. A page without an `end` is over when the player
closes it, which is how an order works: the plugin looks at the account afterwards. Any request may fail
with `signed_out`, for a sign-in that ran out: openSU says so, keeps what it listed and offers the sign-in; or with
`not_signed_in`, where there is none: openSU only offers it, in Settings › System › Plugins and on Library's Add
page. A `list` can answer with the games on the disk all the same and say `signed_out` beside them, as those play without
the account.

An installed game may say the `folder` it is in, by which openSU knows its processes. A game may say it is a `windows`
build, installed or as an install would bring it: openSU then gets Wine first where there is none, and starts what
`launch` names with the player's Wine or Proton and the prefix the game has.

## Manifest

`id`, `name`, `version`, `contract`, `program` per system, `capabilities`, `needs`, `store` (openSU's key of the store
whose games it has, as `epic`, so a giveaway there counts as owned), and `access` in words
the player reads (sites it contacts, folders it uses). `needs` holds groups of plugin ids of which one is
enough, so a sign-in can come from the browser plugin or from a launcher already signed in.

`program` maps a system (`linux`, `macos`, `windows`, `android`, or one processor of it, `linux-x86_64`,
`linux-arm64`) to a list: a program in the plugin's folder, then its arguments. `{data}` in an argument is the
folder openSU makes for the plugin, `plugin-data/<id>` beside its other data. `sdk/plugin/example/plugin.json`
is a whole one. A manifest with `contract` is a program plugin's; one with `api` is a Lua plugin's.

## Trust

A program plugin runs with the player's rights: unlike Lua it is not sandboxed, and `access` is a
statement, not a barrier. The consent page says so. A plugin starts off until the player turns it on, and again after an
update that changes its `access`, wherever it came from: openSU's repository, or a folder the player puts in `plugins/` in
openSU's data folder. A plugin never
gets openSU's stored secrets or its control token, and keeps its own sign-in.

## openSU's repository

`opensu-plugins` on GitHub offers plugins as `opensu-themes` offers themes, through the same code (`src/catalogue/`,
[interface-themes.md](interface-themes.md#get-more-themes)): a signed `index.json` on `main`, and each file addressed by the
commit it was listed at, with its size and SHA-256. An entry has `builds` in place of `files`, a list for each system
(`linux-x86_64`), read at `<repository>/<commit>/plugins/<id>/<system>/<path>`; one without files for the system is not
offered. The list is read when Settings › System › Plugins opens. A plugin that came has to have the entry's id and a
program this openSU can start before it is put in its place.

To publish: `uv run --frozen python -m tools.package appimage plugins` packs openSU's own for Linux (every AppImage build does
too), and the `windows` and `macos` jobs of `ci.yml` pack them for those systems beside openSU's own packages;
`tools.plugin_index add` puts the zips in a checkout of the repository, whose `plugins/<id>/about.json` has the author,
licence and note; commit, then `tools.plugin_index sign`, commit and push.

## In openSU

- `library::Source` is a value that points to its descriptor (`SourceInfo`: key, label, icon, what openSU can do
  with its games). A plugin's has the key `plugin-<id>` and is made by `plugin::program::Programs`, but the plugin
  `epic` is served as `Source::Epic`, so its games keep the ids `epic:<Epic's name>` and all that openSU keeps under them.
- Epic is on while that plugin is (`ShellApp::programsChanged`). A player whose settings had Epic on before is offered the
  plugin at the start (`offerEpicPlugin`); Library's Add page gets it, turns it on and opens its sign-in (`addEpic`).
- `src/plugin/program/` owns the process, the lines, versions and time limits (`Client`, on
  `launch::Conversation`) and the plugins' `library::Provider`. `app::PluginInstallJob` is the one install job and
  `app::JobQuestions` shows what it asks; `app::PluginAccountJob` signs in and out. `launch` is asked on the launch's own thread, so none of it runs on
  the frame loop.
- A game of a plugin is not offered for install to paired openSUs, since its questions are answered here (`SourceInfo::asks`);
  Epic's are, as its plugin asks nothing in an install.
- Settings › System › Plugins lists Lua and program plugins together.

## Order

1. The contract as a JSON schema, a C++ library for plugins, and a checker (`tools`) that runs any plugin
   through it. A small example plugin with known games is the test's ground truth.
2. `Source` as a descriptor.
3. `library`, `install`, `launch` and questions in openSU, shown with the example plugin.
4. The recomp plugin (550) on it, which adds `space` and `saves`.
5. Epic (written, plan 629), then GOG, moved behind it with their old code removed in the same change. fumarole last: it also
   has friends, Workshop and cloud, which need capabilities of their own.
6. Plugins that need plugins, and installing them on demand.

## Open

- Android, read from the code on 2026-12-25 and not tried on a device: an app that targets Android 10 or later may
  not execute a file in its data folder, and openSU targets later ones. openSU's own helpers (fumarole, the runner)
  start because they are installed with the app, in its native library folder. The downloaded Wine is not: it starts
  its programs through the system's own loader, `/system/bin/linker64 PROGRAM ARGS`, when the system refuses them. A
  downloaded plugin built for Android could start the same way, as a dynamically linked program, in the build openSU
  offers itself; Google Play's rules leave it no downloaded programs, so there a plugin would have to come with the
  app. Until that is built, openSU refuses program plugins on Android and says so.
- Windows: written on 2026-12-29 and never built. A plugin runs in a Job Object with its pipes and no console window, as openSU's
  other children there; `program` names the `.exe` under `windows`, and the plugin carries the DLLs it needs beside it.
- iOS cannot start other programs, so program plugins do not exist there.
- The Android-apps plugin (211) and its runtime are not covered yet.
