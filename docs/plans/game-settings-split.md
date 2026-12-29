---
id: 163
title: Split Game settings: the game's own things from how it runs
status: done
created: 2026-12-02
updated: 2026-12-23
---

# Split Game settings: the game's own things from how it runs

Asked 2026-12-02 (ROG Ally): ""Game Settings" is a real problem because it hosts settings like game
cover and also settings that affect all games (unless overriden) like shaders and such (although I
haven't seen shaders there outside of libretro games). We should separate them or move the game
settings game settings like cover art etc into More and make Game Settings like ingame game
settings but also remove it from there and put it in Guide -> Settings but I still want to
maintain like being able to see/open overrides without launching a game so game info screen
should have something that indicates overrides for ingame settings. I think this needs a big
design call. What do you think?"

## Status

Decided 2026-12-02 (the player left the choice to the agent): building the design below.

Built 2026-12-02: More holds the library rows; Game settings holds the settings with Button
mapping leading Controls and Build and Wine prefix under Compatibility (replacing "This game");
the details row reads what changed; Guide › Game settings opens the editor as a panel beside the
game. Not built yet: Steam Input and touch controls under Controls, "Defaults for other games",
game-scope editing without the level sheet (the This game / From … chips), "Applies next launch",
and the game's own rows on Quick settings' Game tab.

## Asked for

- The game's own things (cover art, match, rename and the like) move to the details page's More.
- Game settings becomes the in-game settings, reached from the Guide.
- The details page still shows which in-game settings the game overrides and opens them without
  launching the game.

2026-12-02: the player asked for the design to be drawn up with Fable (asking Fable for both designs, this one and game settings).

## Design (Fable, 2026-12-02; the choice left to the agent)

Principle: Game settings is how this one game runs; More is what the game is in the library;
Settings › Emulators is the only place a value for many games is edited directly.

- Details page rows stay: Play, Update, Download, Add to Home, Hide game, Game settings, More.
- Game settings (one editor, two doors), each category only when it has rows: Emulator, Video,
  Controls (Button mapping, Steam Input for Steam games, touch controls), Frame generation,
  Resolution and upscaling, Core options, Compatibility (Build, Wine prefix; replaces "This game"),
  Reset this game's settings, Defaults for other games.
- More: Choose artwork, Match a different game, Rename, Change file, Copy saves and sync, version
  rows, Uninstall or Remove from library.
- The Game settings row reads "Same as every game", "3 changed: Shader, Frame generation, Button
  mapping" or "5 changed: Shader, Frame generation and 3 more".
- Until 2026-12-29 ([627](a-value-for-every-level-from-game-settings.md) brought the level sheet back): on a game's page a
  row edits that game only: no level sheet; the chip says This game, From
  PlayStation, From every game or Default; the first choice is "Use <value> from <level>", X does
  the same. "Defaults for other games" opens the editor at Every game, Built-in cores, the console
  or the core, titled for who it affects. The level sheet stays in Settings › Emulators only.
- Guide › Game settings opens the same editor as a panel beside the game, titled Game settings;
  Quick settings' Game tab stays and shows the same categories. Rows that cannot change while
  running say "Applies next launch".
- Rejected: Game settings only under Guide › Settings (loses opening overrides without
  launching); keeping the level sheet on a game's page; dropping Quick settings' Game tab.
- Build order: game_details (split rows), mapping_editor (rows for the game's mapping),
  layered_editor (categories for extra rows, Defaults, Reset), game-scope editing, the changed
  summary in details_controller, the Guide's panel, probes, docs.

2026-12-23: shown in hidden runs on Fedora: the game's settings page with its categories and level chips, a
value picked and taken back with X, Defaults for other games, the same editor as a panel over a running game
from the Guide with Launch options under "Applies next launch", and the same categories on Quick settings'
Game tab.
