# Fan ports: the plugin and the SDK

Status: design of 2026-12-29 for plan [603](../plans/port-sdk.md). Nothing of it is built, except what a port declares
([stores.md](../guide/stores.md#your-own-games), 601). The pilot is not started.

Two parts that do not need each other. The **plugin** finds, installs and updates ports. The **SDK** is a small library a
port builds in, so that openSU shows the port's options and does its quick saves, however the port was installed.

## The plugin

The recomps program (550) as a program plugin on the contract in [plugin-programs.md](plugin-programs.md); openSU gains no
second way to install a port. Its `list` gives each port's name, developer, art, the games it holds and its label, the same
three things a `.desktop` entry declares. A port of several games is listed once for each game, and its `launch` answers with
the program and `--title <slug>`. openSU merges each with its game, and ports not installed stand behind Fan ports.

New in the contract: `label` on a listed game. Nothing else.

## The SDK

One C++20 header and source in `sdk/port`, MIT, no dependency but nlohmann/json; the lines are documented, so a port in
another language writes its own. It draws nothing, and a port started without openSU behaves as if it were not there.

- openSU makes a private socket for each game it starts and names it in `OPENSU_PORT_SOCKET`. A port that has the SDK
  connects to it; any other ignores it. So nothing has to be declared, and no port is started to be asked.
- JSON lines both ways with an `id`, `hello` with the contract version first, unknown fields ignored: the plugin contract's
  rules, read by the same code.
- The SDK's thread only reads and writes. The port calls `poll()` once a frame, and requests run there, between frames.

| Request | The port answers |
| --- | --- |
| `options` | Its rows, by section: an id, a name, a value and a kind (switch, choice, number with range and step), whether it needs a restart |
| `set` | The rows as they are after it; the port saves them where it always does |
| `saves` | Whether it can save, load and undo a load right now, and when the last quick save was made; else a short reason |
| `save`, `load`, `undo_load` | Done, or why not, in words for the player |

The port says `changed` when its own menu changes an option or what can be saved changes, and openSU asks again.

**The port stays the owner.** Its options live in its own file and its quick saves in its own folder; openSU keeps no second
copy and never writes them. Its own menu and keys keep working.

## What the player sees

- Guide over the running port: Save state, Load state and Undo load, and Game settings with the port's own sections under
  its label. The global chords for saving and loading act on it too, as they do on a libretro core's game.
- The game's details page, not running: the rows as the port last gave them. A change is kept and sent with `set` at the
  next start, before the first frame. Before a first start there is nothing to show, and the page says so.
- Save and close is not offered: a quick save is not a resume point until the port says it can start from one.

## Limits

- Linux and macOS at first. A Windows port under Wine cannot reach the socket, and Android ports are apps of their own.
- A Flatpak port sees the socket only if openSU passes the folder to it, which it does for that one start.
- A streamed port works from the guest as a libretro game's Guide does, through the host.

## Order

1. `sdk/port`, an example port with known options and saves, and `tools/port_check`, which plays openSU's side against any port.
2. openSU's side: the socket at launch, the Guide's rows, the details page.
3. The pilot, **psxport**: it has one owner for its settings rows (`title_settings`) and one for quick saves
   (`state::QuickSave`, with undo), so one change gives it to every game it runs. The change is its agent's to make.
4. The plugin, from the recomps program, with the pilot's ports in its list. The program does not take
   AppImage releases or releases with several games yet; both come first.

## To decide

- The pilot is psxport rather than fantastic-quest, for the reason above.
- The name of the variable and the contract version are fixed once the pilot ships, so they are settled before step 1.
