---
id: 8
title: Guide chords and their configuration menu
status: resolved
state_items: S032
created: 2026-10-14
updated: 2026-12-23
---

# Guide chords and their configuration menu

Status: done.

Requested: Guide chord buttons with a configuration menu.

## The chord rule

One implementation, `gamepad/chord_gate:ChordGate`, used by the shell's controls
(`input/pad_chords:PadChords`, one gate per pad) and by each pad's virtual pad while a game holds
the pads (`gamepad/pad_translator:PadTranslator`, chords given by `Pads::setChords`).

- Any button may be a chord's modifier; the player chooses. A button is a modifier only while some
  bound chord starts with it, so unbound buttons cost nothing.
- A modifier's press is held back: neither the shell nor the game sees it yet.
- A bound partner pressed while the modifier is held plays the chord. The partner's press and
  release and the modifier's release are swallowed; the game sees neither button. The modifier
  stays a modifier while held, so it can play further chords.
- Any other button pressed while the modifier is held means no chord is coming: the modifier's
  press is let out first, then that button. From then on the modifier is an ordinary held button
  until it is released.
- A modifier released alone under the hold delay (`input/chord_set:holdDelay`, 500 ms) is a tap: its
  press and its release come out together, the release in a report of its own. Held for the hold
  delay or longer and released alone, it does nothing. So Start bound as a modifier still pauses
  a game with a tap.
- Latency: a modifier reaches the game only when it is released (a tap) or let out by another
  button. A game that needs a held modifier alone (an analogue L2 as a brake) does not get it while
  that button starts a chord. An analogue trigger that is a modifier stays at rest on the virtual
  pad until it is let out, then reports its travel.
- The left stick's directions are edges like the d-pad's, so they play chords, but the stick axis
  itself still reaches the game.
- Guide reaches the game only through Guide to the game (Guide + Y as shipped), which presses
  Guide on the virtual pad for a game whose own menu opens on it; a Guide tap opens the Guide
  menu, a long Guide hold does nothing.

## Causes and fixes

- Chords leaked into the game: `gamepad/pads.cpp:Pads::run` wrote every translated event to the
  virtual pad, and `PadTranslator::translate` withheld only `BTN_MODE`. Fixed in
  `PadTranslator::translate`, which now builds the virtual pad from the physical state through the
  gate (`gate`, `sync`, `tap`).
- L2 and R2 chords never fired on analogue triggers: `PadTranslator::translate` made L2/R2 controls
  only from `BTN_TL2/BTN_TR2` on pads without trigger axes. Analogue triggers now press at
  `triggerPressAt` (0.5 of travel) and release at `triggerReleaseAt` (0.3), in
  `pad_translator.hpp`. This also gives `opensu-retro` its L2/R2 (S032).

## Actions and the page

- Chord-capable actions (`takesPadChord`): Quick menu, Volume up, Volume down, Mute, Close game,
  Save state, Load state, Reset game, Devices, Downloads (no chord shipped), Home, Keyboard (the
  on-screen keyboard over the game, `docs/design/on-screen-keyboard.md`). Adding one is an
  `Action`, its row in `shortcuts.cpp:infos` and a case in
  `app/shortcut_router:ShortcutRouter::perform`, which the compiler asks for. Close game and the retro actions toast "no game is running" without a game;
  save, load and reset go through `RetroSession::perform`, which the quick menu shares.
- Shipped chords hold Guide, which no game receives: Guide + A quick menu, Guide + X keyboard
  (Steam's), Guide + Up/Down/Left volume (L2 before; as a modifier it would have kept a held L2
  from every game by default). The game actions ship with none.
- Settings › Controls › Guide chords (`mapping.guideChords`) opens the mapping card
  (`app/mapping_editor:MappingEditor::openGuideChords`), as Button mapping does (plan
  `mapping-picker-tabs.md`, 2026-12-03): each board chip is the held button (Guide; the strip's
  Hold chip picks another) plus that one, with its action or "Nothing"; A puts up the tabbed picker
  on System functions (`app/mapping_choices:MappingOffer::forShellChord`), Remove when set. Chords
  on other buttons are strip chips; + Add chord listens through `ChordCapture` (the first button
  held, then another; B alone cancels on its release); "Restore default chords" puts the chords
  back and keeps the keys. The action's keys are on Controls › Shortcuts, marked "Over a game too".
  A shell chord only performs an action, so its picker has that one tab.
- Storage is unchanged: `shortcuts.pads` in `settings.json`, written by
  `ShortcutEditor::bindChord` / `removeChord` / `resetChords`; nothing to migrate. A change is
  pushed to the pads at once.
- `POST /input guide+a` holds buttons together over the control channel.

## Evidence

- Fail first: `pad_translator_test` failed "Guide + A sends no A to the game" and `pads_test`
  (uinput) failed the same check before the gate; `pad_translator_test` failed "past half its
  travel it is L2" before the analogue triggers. All pass after.
- Unit tests: `chord_gate_test` (the rule, Start as a modifier), `pad_translator_test` (chords,
  taps, long holds, let-out, Start tap reaching the game, analogue hysteresis and modifiers),
  `pads_test` (Guide + A and L2 + X forward nothing; an L2 tap arrives), `shortcuts_test`,
  `shortcut_router_test` (game actions), `mapping_editor_test` (the card: a chord
  given, moved and removed, Hold on L2, Add chord, Restore), `settings_controller_test` (the
  Controls row opening the card), `control_channel_test` and `control_bridge_test` (`guide+a`).
- Hidden shell (`scratch/guide-chords/verify.py`): `guide+a` opens the quick menu, a Guide tap
  opens the Guide menu, `l2+up` raises the volume display, the page is reached at
  "Settings > Guide chords", Devices captured as Guide + B and saved, then `guide+b` opens Devices.
- Parity scene `guide-chords` in `tools/screenshots` (the card, by `/mapping/open guide chords`);
  the quick menu scene now uses
  `guide+a`.

- Hidden run on its own stage (2026-12-23), a uinput Xbox 360 pad and a test game that logs its input: Guide + A, quick
  or under the list, sends the game nothing; L2 + Up as a game chord sends its output and no L2; an L2 tap and a 30 ms
  Start tap reach the game.

## The stick is no d-pad

Found in that run: the left stick's directions counted as the d-pad for a chord. With a chord on L2 + Up, holding L2 to
aim and walking forward played it, and the stick coming back first let the d-pad's Up through to the game.
`PadTranslator::gate` and `PadChords::feed` now leave stick directions out of the chords.
