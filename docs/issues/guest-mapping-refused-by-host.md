---
id: 518
title: A remote play guest's button mapping never reaches the host
status: resolved
symptom: a button mapped on the guest does nothing or its own press in the streamed game
state_items: []
tags: [remote-play, input, mapping]
created: 2026-12-24
updated: 2026-12-24
---

# A remote play guest's button mapping never reaches the host

Found 2026-12-24 while recording the trailer: with RB set to send X for Hades on the guest, the
mapping card shows it, and RB does nothing in the game the host streams. The host never logs
`the guest's pad plays with its mapping of ...`. The guest needs only the shipped shortcuts.

## Cause

`stream/stream_wire.cpp:readPadMapping` refused the whole mapping when one entry held a button
outside `gamepad::padButtons`, and `host_stream.cpp` dropped it without a word.
`input/button_map.cpp:forwardMap` adds every chord of `Action::GuideToGame`, which ships as
Guide + Y (quick settings + Y on a ROG Ally), so every guest with the shipped shortcuts sent a
mapping the host refused. A mapped back button did the same. Past the wire two more places left
those buttons out: `app/remote_input.cpp` never sent Guide or quick settings, and
`gamepad/remote_pad.cpp:follow` played only the virtual pad's own buttons.

## Fix

- The wire carries every button openSU names; an entry with a number this openSU does not know is
  left out and the rest is kept. The host logs a mapping it cannot read.
- `RemotePad::follow` gives its translator the back buttons, Guide and quick settings as a pad's own
  keys, a chord's modifier first. Alone they stay from the game, as on a pad held here.
- `RemoteInput::chords` sends Guide and quick settings while held, and the trigger of a chord this
  openSU takes out of the presses but the host plays (Guide to the game).

A Guide gesture (hold, double tap) set to "Guide to the game" still does nothing in a stream: the
pads here play it, and the host has no gesture to play.

## Evidence

Two runs with the same build (0.7.2-757-gb75a53575), the same mapping and the same presses:

- shipped shortcuts: no log line on the host, no swing at any RB press;
- `shortcuts.chordButton` set to `none` on the guest: `the guest's pad plays with its mapping of 1
  buttons and 0 chords`, and every RB press swings the sword.

Fixed, 2026-12-24 (0.7.2-791-ge4e662597, two hidden openSUs, Hades, shipped shortcuts): the host logs `the guest's pad
plays with its mapping of 1 buttons and 1 chords`, and RB swings the sword in the trailer's take. Guide + Y and a back
button were pressed only in `tests/gamepad/remote_pad_test.cpp`, not from a handheld.
