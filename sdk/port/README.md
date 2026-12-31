# openSU port SDK

For the maker of a fan port. With it, openSU shows the port's own options in its menus, does the port's quick saves
and starts its online games, however the port was installed. A port started without openSU behaves as if the SDK were not there. The design is in
[port-sdk.md](../../docs/design/port-sdk.md).

- `port.hpp`, `port.cpp`: the C++20 library, MIT, needing only nlohmann/json. Copy the two files or build this folder.
- `contract.schema.json`: every line and result, version 1. It is the contract; a port in another language writes the
  lines itself.
- `mods.schema.json`: the file a game describes its mods in, version 1.
- `example/`: a small port with three options, quick saves, an online game and mods (`example_port FOLDER`).

## Adding it

1. Fill an `opensu::port::Port`: the name, the version, and the callbacks the port has something for.
2. Make a `Link` of it once the settings are read, and call `poll()` right after, before the first frame: that sets what
   the player changed in openSU while the port was closed.
3. Call `poll()` once a frame, on the thread that owns the settings and the saves. Every callback runs inside it.
4. Call `optionsChanged()` when the port's own menu changes a row, and `savesChanged()` when what can be saved changes.
5. A port with online play says so with `X-OpenSU-Online` in its `.desktop` entry ([keys](../../docs/guide/stores.md)). It
   fills `online`, `host`, `join` and `leave`, and calls `onlineChanged()` when there is a code to give, when a friend comes or
   goes and when the game ends. The connection, the code and its rules stay the port's: openSU shows the code and passes on
   the one the player pastes. `host` and `join` may come in the first `poll()`; go straight into the game then, past the
   menus. Throw `Refused` with a reason when it cannot be done now.
6. If the online game needs files the friend may lack, mods or levels, fill `share` with those the port's makers may give away,
   and `receive` to take them on the friend's side: it is called before `join` with a folder that has them at the same paths.
   Where all of the port is free, `share` can give the port itself too (`port`, `program`) to a friend without it. Never share a file taken from a commercial disc, ROM or install. openSU sends them only to a friend it invited.

7. A port that takes mods describes them in a JSON file (`mods.schema.json`; `example/mods.json` is a small one): where they lie,
   whether one is a file or a folder, and which fields of a mod's own file hold its name, version and author. It ships the file
   beside its program and names it with `X-OpenSU-Mods` in its `.desktop` entry (an AppImage, which openSU does not look into, writes
   it to its own data or config folder and names it from the home folder, as `~/.config/mygame/mods.json`). That is enough
   for openSU to install and remove mods, with or without the SDK. With `mods` and `turnMod` filled, openSU also shows which are
   on, turns them on and off and tells why one does not load; `orderMods` is for a port where the order matters. Which are on is
   kept by the port, whose own mod menu keeps working: call `modsChanged()` when it changes something. A port that takes archives
   from the internet and unpacks each into a folder of the same name says `files` with `unpacked`; openSU then puts the archive
   there as it is, and takes both away again. `mods` is asked after each such change: unpack what is new, forget what is gone.
   While the port runs, openSU touches only the archive: a folder whose archive is gone or changed is the port's to delete or
   unpack anew, once no game uses it.

8. A port that can write down where the game is, and start from it again, fills `suspend` and `resume` and sets `saves().suspend`
   while that is possible. Both only ask: do it when the game can, between two frames or once it is up. After `suspend`, write to the
   port's own folder, call `suspendDone()`, then close the port. `resume` comes in the first `poll()` of the next start: go back there
   and call `resumeDone()`. Give either a reason when it failed. Then a suspended game takes no memory and outlives a restart of the
   machine. Without them openSU does not offer to suspend the game.

The port stays the owner: `set` keeps the value where the port always keeps it, and the saves are the port's own files. An
option's id stays the same between versions.

On Windows, a build of its own or one under Wine, `Link` does nothing.

## Checking it

    uv run --frozen python -m tools.port_check -- PROGRAM ARGS...

plays openSU's side against the port and changes nothing. `--set` sets every option to another value and back, and `--saves`
makes a quick save, loads it and undoes the load; give those a port whose settings and saves may be written. `--suspend` has it suspend itself
and starts it again from there. `--online` hosts a
game until there is a code, looks for the files it shares, leaves it and gives a code that is none. `--mods FILE` reads the file
it describes its mods in and names the mods that lie there; `--set-mods` turns the first one over and back.
