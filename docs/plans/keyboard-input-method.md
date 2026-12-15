---
id: 299
title: openSU's keyboard as the OS's input method
status: in-progress
created: 2026-12-15
---

# openSU's keyboard as the OS's input method

Asked 2026-12-15 (Fedora), through opensu-os plan 12 (`docs/plans/own-keyboard.md` in opensu-os,
208854c): the opensu-os image uses openSU's daisy keyboard as the system's on-screen keyboard
instead of Plasma's, one keyboard for the OS and openSU. The image pins openSU by revision and
builds the program from it.

## Design

- The library `opensu::keyboard` (`src/ui`): the model (`on_screen_keyboard`, which gives
  `KeyPress`), its painter, and what a pad button does on it (`keyboard_buttons`, taken out of
  `app::KeyboardPad`, whose navigator and game parts stay in the shell). It links only gpu2d,
  `opensu::grid` and `opensu::glyphs` (button glyphs, hint row, round shapes, the interface text,
  the panel fade and the palette), not `opensu_ui`. The style setting (`input/keyboard_style`)
  stays in `opensu::input`, which the glyphs link for the device last used and the key names.
- The program `opensu-input-method`, a target next to the shell:
  - speaks input-method-unstable-v1 (`zwp_input_method_v1`, `zwp_input_panel_v1`), as KWin offers
    it to the program named by `kwinrc` `[Wayland] InputMethod` and plasma-keyboard uses it:
    `activate` gives a context for the focused field, characters go out with `commit_string`,
    Delete, Done and the caret with `keysym`;
  - draws the keyboard in one SDL window whose surface takes the `zwp_input_panel_surface_v1`
    role (SDL's custom surface role), with gpu2d, sized from the output's logical size and never
    wider than it;
  - reads the pads through SDL and applies `pressButton`, touch and the mouse as in the shell;
  - takes its style from openSU's `keyboard` setting, the daisy wheel without one.
- Proof: a nested KWin (`kwin_wayland --virtual --inputmethod opensu-input-method`), a frame of it
  typing into a text field at scale 1 and at 1.5.

## Progress

- 2026-12-15: the `opensu::keyboard` and `opensu::glyphs` libraries split out of `opensu_ui`; the
  shell's keyboard unchanged (search's wheel shown typing and sharing its screen in a hidden run).
