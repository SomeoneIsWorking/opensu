# Fan ports: the plugin and the SDK

Status: design of 2026-12-29 for plan [603](../plans/port-sdk.md), online play
added the same day. Built: what a port declares
([stores.md](../guide/stores.md#your-own-games), 601), the SDK with its example port and checker
([sdk/port](../../sdk/port/README.md)), and openSU's side of it (`src/port`, `src/app/port_session.*`). Online play's messages are built on both
sides (2026-12-30), its rows in openSU are not. The pilot and the plugin are not started.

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
- `hello` brings the options changed while the port was closed. The SDK waits for it at the start, half a second at most,
  so the first `poll()` sets them before the first frame.
- The contract is `sdk/port/contract.schema.json`, version 1.

| Request | The port answers |
| --- | --- |
| `options` | Its rows, by section: an id, a name, a value and a kind (switch, choice, number with range and step), whether it needs a restart |
| `set` | The rows as they are after it; the port saves them where it always does |
| `saves` | Whether it can save, load and undo a load right now, and when the last quick save was made; else a short reason |
| `save`, `load`, `undo_load` | Done, or why not, in words for the player |
| `suspend` | That it will, or why not; the end of it comes in a line of its own, after which the port closes by itself |

The port says `changed` when its own menu changes an option or what can be saved changes, and openSU asks again.

**The port stays the owner.** Its options live in its own file and its quick saves in its own folder; openSU keeps no second
copy and never writes them. Its own menu and keys keep working.

## Playing online

Asked 2026-12-29. A port with netcode of its own is hosted and joined from openSU, and starts straight into the game with the
friend, past its own menus.

**Declared before a first start**, in the `.desktop` entry as the rest is: `X-OpenSU-Online=2`, the most players of an online
game. A port of several games names the ones it is for: `X-OpenSU-Online=spyro1:2;spyro3:2`. Without it nothing is offered
(`library::splitPorts`).

**Two ways in, one row.** The game's page has Play online, as a libretro game's has ([online.md](online.md)):

- **Host a game.** The port starts and makes the code; openSU shows it with Copy, and in the Guide while the game runs.
- **Join a friend.** The player pastes the code.

The Guide's Play online stays while the port runs: the code with Copy, the field for the friend's reply, Leave, and Host and Join
again once a game is over. A new code and a failure are told as they come (`app::PortSession`, `app::PortOnline`).

An invitation to a paired openSU goes over their own sealed link and names the game too: the card has Invite <name> for each on the
LAN beside the code, and the friend there is asked and presses Join (`app::PortInvites`, `POST /lan/invite/port`). A friend without
the port is offered it first where its makers give it away, and told of the invitation otherwise. Anyone else gets the code by whatever
the player sends it with.

**On the socket:**

| Message | Meaning |
| --- | --- |
| `start` in openSU's `hello` | `host`, or `join` with the code. The port reads it before its first screen; without it, it starts as always. Why it could not is `refused` in its answer |
| `host`, `join`, `leave` | The same to a port already running; it refuses with a reason when it cannot now |
| `share` | Asked with each new code: the files a friend may be given for this game, as a folder and the paths in it, and the port itself where it is free |
| `given` in `start` and `join` | On the friend's side, the folder those files are in there; the port reads or copies them before it joins |
| `online` | Asked at the start and whenever the port says `changed`: where it stands (`idle`, `waiting`, `connecting`, `playing`, `ended`), the code to give, the players in it, a failure in words for the player and whether it can be tried again. A port without online play does not know the request |

- The code is the port's own, unchanged: a friend without openSU pastes it into the port's own menu, and a code from there
  works in openSU. openSU does not read it.
- The code goes over the socket only, never as a start argument (other programs can read those) and never to a log.
- The port owns the connection, its rules and its versions. openSU opens no network path for it and sends nobody the code
  or an address. There is no public list of these games.
- A question only the game can ask, such as whether to leave a running level, is the port's own screen.
- `waiting` does not mean nobody plays: a host may play on until the friend is there. A new code can come at any time, one for
  each friend, and openSU shows the newest.
- The joining side can have a code to give too: a reply the host has to enter, where the direct way in is closed. openSU
  shows it with Copy, and the host's row takes it.
- A port that is another version says so as a failure, never as `connecting` without an end.
- A port that never connects to the socket after `start` is shown at its own menu, and openSU says after 30 seconds to host or join
  there.

**Files a friend may be given (`share`, 647).** The port says which of its files its makers may give away: the game itself when it is
free, mods, levels, settings. Files taken from a commercial disc or ROM are never among them. The port owns its connection and openSU
has no path of its own to a friend who has only a code, so openSU gives them only to a paired openSU it invited; a friend with the
code alone gets nothing from openSU.

What an online game needs beside the port (`content`):

- The host's openSU lists them on its shelf under an id nobody can guess (`lan::RomShelf::give`), which goes with the invitation, as do
  their number and size. Only those files are given, only until the game ends, and to an invited friend who may copy nothing else too.
- The friend's question says how many files come and how large they are. Join takes them (`app::GivenFiles`) over the sealed link, each
  checked by its hash, shown in Downloads; then the port starts with the folder they are in, `<data>/ports/given/<game>`. The next
  invitation's files take their place, and one that did not change is not sent again.
- The port decides what it does with them. openSU writes nothing into the port's own folders and lets none of them run.

The port itself (`port`, with the program that starts it), for a friend without it, where all of it is free:

- It comes the same way, and first. `app::settlePort` moves it into the first games folder, under a name nothing there has, and writes
  a `.desktop` entry beside it with what the host's entry says (`app::giveShared`: name, cover, label, games, players). Once the library
  has it, the friend's side goes on as if it had been there: the `content`, then the game.
- A friend whose device cannot run the host's build, or who has no games folder, is told so in place of the question.
- What the port still needs from a disc or ROM is the friend's own to bring; the port asks for it itself.

**Ports without netcode.** A port for several players on one machine declares `X-OpenSU-Players=2`. Its row is Play with a
friend: the port runs here, and a paired openSU is let in as the next player through remote play's Play together. The friend
needs no copy of the port, but sees a stream, with a stream's delay, and has to be on the same network. Beyond it the stream
would need the path Lucent makes for online play; that is a plan of its own, not part of the SDK.

**First port: X-Men Legends II.** It joins friends by a code over Lucent's transport, and the friend who enters the code is
taken into the host's game. Its agent agreed to these messages on 2026-12-29. It hosts from the newest save with no menu, and a
join shows its loading picture until the game's own front end is up. It declares two players, the most that were tried. It
does not report another version yet, which it has to first.

## What the player sees

- Guide over the running port: Save state, Load state and Undo load, and Game settings with the port's own sections under
  its label. The global chords for saving and loading act on it too, as they do on a libretro core's game.
- The game's details page, not running: the rows as the port last gave them. A change is kept and sent with `hello`
  at the next start (`<data>/ports/<game>.json`, with the rows). Before a first start openSU cannot know that a game has the
  SDK, so the page shows no rows for it.
- Save and close is not offered: a quick save is not a resume point.
- Suspend game, only for a port whose `saves` has `suspend` (650): openSU asks `suspend`, the port writes where it is to its own
  folder, tells that it has, 20 s later at most, and closes; one still open 10 s after that is closed. The time is kept in `<data>/ports/<game>.json`, the page says when
  it resumes from and offers Start fresh, and the next `hello` has the `start` `resume`. It outlives a restart of openSU and of the
  machine. A port that refuses goes on, and openSU shows why. The port tells when it went on from there; until
  then, and when it crashed on the way, the game is still suspended. One that cannot says why and starts as always; openSU
  asks again at each start until Start fresh or the next suspend. A game whose last remote player left suspends itself the same way,
  and closes when it refuses, as every other game does.

## Mods

In work (646), designed in [the plan](../plans/port-sdk-mods.md). A game describes how it takes mods in a JSON file beside its
program ([mods.schema.json](../../sdk/port/mods.schema.json), version 1), so that openSU can read it while the game is closed:

- `folder`: where mods lie, inside the player's data or settings folder or beside the program, never the whole of one and never
  outside it.
- `files`: the endings of a mod that is one file. `folders`: a mod that is a folder, the JSON file it is known by, and which fields of
  that file hold its name, version, author and the game version it was made for.
- `ordered`, `restart`: whether the order matters, and whether a change needs a new start.
- `sites`: the game's page at a mod site; one openSU does not know is passed over.

The `.desktop` key `X-OpenSU-Mods` (`library/game_folder`) names the file. `app::ModsController` owns the page, opened from the
game's page and the Guide; `port::ModShelf` reads the folder and does the writing:

- A mod comes from a file picked on the page, or from one opened with openSU, which is offered to each game that takes it.
- `look` reads the archive without writing and names its mods, their size and any program code in them, which the question says.
- `install` unpacks into a folder of its own there and then moves the files in, so a failed one leaves nothing. A path leading outside the
  mod, two entries of one name, and a mod that is there but was not installed by openSU are refused.
- What openSU installed is kept in `<data>/ports/<game>-mods.json`, with the site's mod and file it came from; `remove` takes away
  only those files.

Browse shows the `sites` openSU knows, `thunderstore` (`game`: the community's name in its address) and `gamebanana` (`game`: the
game's number there). `port::ModSite` says what to ask a site and reads its answers, `app::ModBrowser` asks on a thread. A download
stays on the site's own hosts over HTTPS and ends when it grows past the size the site gave. It then goes the way of a picked file,
and asks first only when it holds program code.

Over the socket, `mods` has the game read its folder again and answer the mods it sees (`id`, `on`, `problem`, in load order), and
`set_mods` turns them on or off and orders them. A change made while the game is closed is kept in `<data>/ports/<game>.json` and
sent with `hello`. The game's own file stays the authority. A game that tells nothing of its mods shows them without switches.

`port::readModRules` reads it and refuses one that would put a mod elsewhere. `tools/port_check --mods FILE` does the same for the
game's maker and names the mods that lie there.

## Limits

- Linux and macOS at first. A Windows port under Wine cannot reach the socket, and Android ports are apps of their own.
- A Flatpak port does not see the socket yet: openSU has to pass it the folder for that one start.
- A streamed port's rows are not shown on the guest yet; a libretro game's Guide does it through the host.

## Order

1. `sdk/port`, an example port with known options and saves, and `tools/port_check`, which plays openSU's side against any port.
2. openSU's side: the socket at launch, the Guide's rows, the details page.
3. The pilot, **psxport**: it has one owner for its settings rows (`title_settings`) and one for quick saves
   (`state::QuickSave`, with undo), so one change gives it to every game it runs. The change is its agent's to make.
4. Online play: the messages in `sdk/port` and `port_check` (built), openSU's rows, `share`, then X-Men Legends II.
5. The plugin, from the recomps program, with the pilot's ports in its list. The program does not take
   AppImage releases or releases with several games yet; both come first.

## Decided 2026-12-29

- The pilot is psxport, after 601, 602 and the Epic plugin have landed.
- The variable is `OPENSU_PORT_SOCKET` and the contract version 1. Both are fixed once the pilot ships.
