---
id: 9
title: Custom button mappings per game and per emulator, with chords
status: open
created: 2026-10-14
updated: 2026-12-25
---

# Custom button mappings per game and per emulator, with chords

Status: partial. Model, store, scopes, forward path, game chords, editor and the Steam Input
switch are built and tested, with key outputs and the tabbed picker; a single button doing a
system function, the switch reaching Steam and the hardware checks below are not.

Requested: custom button mappings for games and emulators (emulated games sharing a config), chord buttons included.

## Built

- **Model** (`input/button_map`): a `ButtonMap` keeps what each pad button sends (`PadOutput`, a
  set of pad buttons: one, several such as Select + Start, or none) and a list of chords, each
  sending a `PadOutput` or performing a shell `Action` a chord can do (`takesPadChord`). Guide is
  openSU's: it is never mapped, never an output, and never part of a game chord. A button row
  takes pad outputs only; actions are only on chords. `forwardMap` turns a map into the pads'
  `gamepad::ForwardMap` (`gamepad/forward_map`), leaving out action chords and any chord the
  shell binds.
- **Mouse outputs** (`docs/plans/stick-as-mouse.md`): a stick can be the game's mouse and a button
  one of its buttons, played by `app/pad_mouse`; the virtual pad gets neither.
- **Scopes** (`input/mapping_scopes`, on `settings::Layer`): like any layered setting, each button
  and each chord comes from the game's level, else its emulator's (catalog id), else its system's,
  else the global one, else the button sends itself; the keys come from `library::layerKeysOf`.
  A level keeps only what it sets (`ButtonMap::overlay`, `merged`, `sourceOf`); a button set to
  itself there goes over what is under it, and a chord kept sending nothing (`blockChord`) takes
  an inherited chord away at that level. Libretro keeps no mapping. The Steam Input
  switch is global plus an optional per-game choice; while it has a game, `resolve` gives no
  mapping.
- **Store** (`settings/mapping_store`): `<config>/opensu/mappings.json`
  (`{"global", "systems": {key}, "emulators": {id}, "games": {id}, "steamInput": {"global",
  "games"}}`), written
  whole through `fileio::writeWhole` (temp file and rename). A damaged file or entry is warned
  and left out.
- **Forward path**: at launch the shell resolves the game's map (`MappingEditor::forGame`) and
  `app/pad_owner:PadOwner::hold` gives the pads its `ForwardMap` and the chord set its chords.
  `PadTranslator` applies it to the virtual pad only; the shell's controls stay unmapped, so the
  Guide menu and every shell page navigate as before. A trigger mapped to a trigger keeps its
  travel. `opensu-retro` reads the virtual pad, so it gets the same mapping with
  `retro/joypad`'s one fixed table unchanged.
- **Game chords** (`input/chord_set:ChordSet`): the shell's chords plus the running game's. A
  chord both bind is the shell's. The gate's rule applies to game chords too: the modifier tapped
  under the hold delay reaches the game (as its mapped output), held it is a modifier, and a
  chord's buttons never reach the game. A pad chord's outputs are held until either button is
  released. An action chord goes through `app/shortcut_router` like a shell chord. While a game
  runs, its chords' modifiers are chord modifiers for the shell's gate too.
- **Chord list**: holding a modifier lists the shell's chords on it, then the game's ("Sends
  Select + Start" for a pad chord, the action's name otherwise) (`ui/chord_hint`).
- **Editor** (`app/mapping_editor`, `ui/mapping_page`, `ui/mapping_board_layout`,
  `ui/mapping_page_painter`): the details page's Controls button opens the
  game's own map; Settings › Controls opens the global map, an emulator's (Left and Right pick the
  emulator, A opens it), and has the global Steam Input toggle. The card is a controller board: a
  faint silhouette with a chip per pad button in its place (shoulders on top, d-pad and left stick
  left, face diamond and right stick right, Select and Start between; no Guide) and beside each,
  toward the nearest edge, what it sends: dim when it sends itself, in the accent when changed (its
  glyphs, or "Nothing"). Under it a strip: one chip per chord (`[mod] + [trigger] → output`,
  scrolled to focus), "+ Add chord", then at the right Steam Input (game page only) and the reset
  to what the scope inherits (when the scope has its own map). The direction buttons move to the
  nearest chip that way (gpu2d's `ui::nearestInDirection` on the design-size layout). Item ids are those of the
  control channel: `steam`, `button.<name>`, `chord.<mod>.<trigger>`, `add`, `reset`. A on a chip
  opens a picker popover beside it, flipped to stay inside the card, headed by the source glyphs
  and an arrow, its tiles in lines by group and moved over in 2D, opened on the choice in force
  (`app/mapping_choices:MappingOffer`). Its tabs, down its left side and stepped with LB and RB,
  are Steam Input's (plan `mapping-picker-tabs.md`): Controller buttons (face, shoulders, d-pad,
  sticks, Select and Start, then Nothing and Select + Start; a chord's Select + each instead),
  Keyboard keys, Frequent shortcuts (key combinations, Alt+F4 among them) and, for a chord, System
  functions (openSU's actions); Remove is on every tab when the chord exists. A tab that runs
  past the popover has the toolkit's scroll thumb beside it and its last line cut in half. Steam
  Input's three settings have no tabs. B closes it. Add chord dims the board under "Hold a button, then
  press another" (`app/chord_capture`, shared with `ShortcutEditor`), B alone cancels, and Guide and
  the shell's chords are refused.
- **Levels on the page**: the levels it was opened over are tabs at the right of the title, least
  specific first (a game's: All games, its console, its emulator, This game; an emulator's: All
  games and the emulator; All games alone), the edited one filled; LB and RB pick it (the probe's
  `level.<kind>`). Each chip shows what applies at the level edited, in the accent when that level
  sets it, ink when inherited, dim when it sends itself; the note line names the focused item's
  source ("L1 sends R1, from mGBA", "set for This game", "· This game sets it over this"). A pick
  sets it at the level edited; Remove (on a button or chord the level sets) puts back what is under
  it, and Remove on an inherited chord turns it off at that level ("Off"). Clear <level> empties
  the level.
- **Steam Input**: while on for a game, its page says "no mapping applies; openSU's chords still
  work", and a button row or Add a chord is refused with "Steam Input has this game's controls;
  turn it off here to map its buttons". Shell chords keep working. A Steam game's page also notes
  that Steam may read the pad itself.
- **Motion**: `Pads` grabs a pad's gamepad evdev node only. Its "Motion Sensors" node is read,
  never grabbed, into the pad's virtual DualShock 4 (`astro-bot-no-gyro-swapped-buttons.md`);
  hidraw is never opened. `pads_test` holds a fake motion node (`INPUT_PROP_ACCELEROMETER`) while
  the pads are held: it is not a pad, the test's own grab of it succeeds, and its events stay
  readable.

- **Mouse and touch** (`MappingPage::press`, `scroll`; `MappingChrome::Surface`): a press on a button or on what it sends
  shows its bindings, one on a binding opens its picker, one on a tab or tile takes it, one beside the picker closes the
  picker and one beside the card closes the page. A drag and the wheel scroll the picker and the bindings.

### Decisions

- The layered config UI (reported 2026-12-08, device not stated: button mapping shows no layers; a
  button set does not say for which layer, and the layer cannot be picked as other settings' can): a mapping is layered per button and chord like any
  setting, replacing the earlier whole-map-per-scope rule, and the page picks the level edited.

- Shared config is per emulator, not per system.
- A button is edited by picking from tiles, not by pressing the new output: B is both an output
  and the way back.
- A mapped chord on Start: a tap of Start under the hold delay sends Start's mapped single-press
  output, a hold plays the chord.
- A changed mapping applies at once, to a running game too (`ShellApp::replayMapping`); the Guide menu's Game settings
  leads to it.

## Not built

- **Page look**: the board is not settled with the player. Options to revisit: labels only on
  changed buttons, a two-step chord picker, a changes-only page with press-to-pick.
- **How the switch reaches Steam.** openSU stores the switch and applies its own side (no mapping
  while on). Still to measure on a running client: whether Steam honours the per-app
  `UseSteamControllerConfig` in `localconfig.vdf` or needs a `SteamClient` call, and whether
  handing Steam openSU's virtual pad is workable (Steam would also see the hidraw pad: doubled
  input).
- A `runner_test` run of `opensu-retro` against a remapped virtual pad; `pads_test` covers the
  virtual pad it reads.

## iiSU reference

iiSU has no button remapping. The dex has no `input_player*`, `.rmp`, "controller profile" or
"button layout" strings. It reads `retroarch.cfg` only to find `libretro_directory` (`qo3.z`). Its
only input mapping is the global "Swap A/B and X/Y" (`swap_abxy`, `jj2.V`, `so7.java:552`) plus
"Swap A/B glyphs". It has a per-console emulator and core override (`lm7.java`, `kp3.java`). This
card is therefore openSU's own design. iiSU's swap A/B maps onto a global profile with A↔B and X↔Y
swapped.

## Motion sensors: measurement still needed

Emulators with gyro support (Cemu, Dolphin, Eden, Citra and others) must still get the real pad's
motion. `pads_test` shows a motion node is never grabbed and stays readable while the pads are
held; whether an emulator then reads it has not been seen. To measure on a DualSense or Switch
Pro: run an emulator under openSU with the pad held and check its gyro input. Measure at the same
time whether SDL's HIDAPI drivers, which read hidraw directly, let an SDL emulator see the real
pad's buttons too (doubled input, and the mapping bypassed). If so, the fix belongs here:
`SDL_JOYSTICK_HIDAPI=0` in the game's environment (motion then comes from the evdev motion node),
or a virtual pad that carries motion.

## Tests

- `button_map`: what a map takes and refuses, names, `forwardMap` (shell chords left out), scope
  resolution order, whole-map override, Steam Input global and per game.
- `mapping_store`: round trip, missing and damaged file, damaged entries left out, a save into a
  folder that cannot be written fails and leaves the old file whole with nothing beside it.
- `mapping_editor`: a game's page (its item ids, every item and picker tile reachable by the
  direction buttons), a pick kept on disk, an emulator's map shared and copied into a game's own,
  a chord heard then given an output or an action or removed, Guide and shell chords refused,
  Steam Input refusing and dropping the mapping, Settings › Controls rows.
- `mapping_page`: spatial focus (straight ahead before diagonal, the cone), moves over the board
  and strip, the strip scrolled to a chord with Reset kept apart, every chip and callout on the
  board without overlaps at three frame sizes, the picker's lines and 2D moves, the popover inside
  the card for every item and picker with the focused tile in view, and beside A's chip; the
  picker's tabs (only the tab's tiles laid out and reachable, one popover size on every tab, LB/RB
  stopping at the ends), the scroll span and half line when a tab runs past the window.
- `pad_translator`: a mapped button, a mapped trigger's travel, Guide never mapped, a game chord
  holding its outputs, a mapped Start tap.
- `pads` (uinput): a remapped A reaches the virtual pad as B while the shell hears A; a motion
  node is never grabbed.
- `shortcuts`, `chord_hint`: game chords join the shell's, the list shows them.
- `settings_controller`: the Controls page's mapping rows.
- Parity scenes `game-mapping`, `mapping-picker`, `mapping-listening`, `chord-picker`,
  `global-mapping`.

## Only on hardware

- A real pad remapped in a native game, an SDL game and a standalone emulator.
- A Steam game whose pad Steam reads through hidraw (the mapping does not reach it).
- Gyro in Cemu, Dolphin or Eden with the pad held (the motion node above).
- A Start tap in a game that polls.
- Doubled input from SDL's HIDAPI drivers reading hidraw in an emulator.

## A button does an action of openSU's (2026-12-23)

A single button can now carry a shell action: `ButtonMap::actions`, kept by `mapping_store`, offered
in the picker's System functions tab and performed by the shell while the game has the controls
(`ShellApp::handleEvents`, `ShortcutRouter::actFrom`). The game does not get that press.

Left, and only a pad in hand shows it: map a button in a native game and in one standalone emulator,
press it, and see the game do the mapped thing.

Shown 2026-12-25 in hidden runs with kernel test pads: in a native SDL game a button mapped to the wheel turns it and one
mapped to a click clicks, and the game gets neither as a pad button. A key goes out on a uinput keyboard, which the
desktop gives to its own focused window and not to a hidden run's stage, so a hidden run now presses none and keys are
still to be seen in a game.

Shown 2026-12-25 in a hidden run by finger alone: Y, its binding, the Keyboard keys tab, back to Controller buttons, the A
tile (Y sends A, set for this game) and a tap beside the card; the mouse the same as far as the picker. Every list fitted at
that size, so scrolling is covered by `mapping_page_test` only.
