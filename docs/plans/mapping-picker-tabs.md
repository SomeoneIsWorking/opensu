---
id: 195
title: The mapping picker in tabs, and Guide chords on the same system
status: done
created: 2026-12-03
updated: 2026-12-23
---

# The mapping picker in tabs, and Guide chords on the same system

Asked 2026-12-03 (Fedora desktop), with a screenshot of Controls › Button mapping › every game,
R5's picker open (pad buttons, key caps, Nothing, then a grid of keys running off the bottom): this view does not show there are more options below; categories are wanted, perhaps tabs as Steam has (controller buttons, keyboard keys, frequent shortcuts, system functions such as screenshot and volume), and Guide chords should use the same configuration system

The player, 2026-12-08 (Fedora desktop), with a screenshot of R5's picker on Frequent shortcuts
("R5 →" at its top, the tabs and a grid of shortcut tiles with empty space below): what R5 is; and this view could be better and somewhat larger, showing more

The player, 2026-12-08 (Fedora desktop), with a screenshot of the larger picker over the mapping
card: a modal over a modal should put the backdrop under the topmost one only, and the header can
simply read "Mapping for <input>".

## Status

Built 2026-12-08, shown in a hidden run; not yet seen on the Ally or by the player.

- **More below.** A tab longer than the popover shows the toolkit's scroll thumb
  (`gpu2d::ui::scrollThumb`, as the shelf's and the toolkit lists' bars) beside its tiles, and the
  popover's height is cut through the middle of a line, so the half-shown line says there is more.
  The window scrolls to keep the focused line and half the next in view
  (`ui/mapping_board_layout:placePopover`).
- **Tabs.** The picker's tabs stand down its left side, the chosen one filled with the accent bar as
  the toolkit's side tabs (Settings, Devices) draw it; LB and RB step them, stopping at the ends, and
  the hint row says so. The popover keeps one size on every tab. Tabs, in Steam Input's order
  (`app/mapping_choices:MappingOffer`):
  - Controller buttons: the pad buttons, Nothing and Select + Start (a chord: Select + each).
  - Keyboard keys: every key a mapping can press, the menus' keys first.
  - Frequent shortcuts (the player's frequently used shortcuts, shortened to fit the tab): Esc,
    Enter, Tab, Space, Alt+Tab, Alt+F4, Alt+Enter, Ctrl+C, Ctrl+V, Ctrl+X, Ctrl+Z, Ctrl+Y, Ctrl+A,
    Ctrl+S. `input::Combo` gained Alt for them (sent as Left Alt by the virtual keyboard, named
    `alt+` in `mappings.json`).
  - System functions, on a chord's picker: the actions a chord performs (`takesPadChord`): Quick
    settings (the Guide menu on Volume), Volume up, Volume down, Mute, Close game, Save state, Load
    state, Reset game, Devices, Home, Downloads, Keyboard, Guide to the game. Remove is on every tab.
- **Guide chords on the same system.** Settings › Controls › Guide chords opens the same card
  (`MappingEditor::openGuideChords`): each board chip is Guide plus that button with its action or
  "Nothing"; A puts up the same picker on System functions; Hold on the strip picks another held
  button; + Add chord hears one; Restore default chords. Its own Settings pages (per action, named
  from two lists) are gone; their keys are on Controls › Shortcuts, marked "Over a game too". A Guide
  chord is stored as before (`shortcuts.pads`), so nothing migrates.
- Probes `/mapping/open` and `/mapping/pick` drive the card (`docs/guide/environment.md`).
- **Named and larger** (2026-12-08, the player asking what R5 is): the header writes the button in words
  after its glyph (`gamepad::spokenName`: R5 is the "Lower right back button"), and a tabbed picker
  fills the card under its title, over the note and the board, so its grid is 638 dp wide instead
  of 400: every keyboard key shows at once on Keyboard keys. Shown in a hidden run on Fedora.
- **The topmost modal** (2026-12-08): a tabbed picker is the card's modal (`MappingPopover::modal`):
  the one backdrop is drawn over the card and under it, the picker reaches over the card's hint
  row, which is its own, and its header reads "Mapping for" and the input ("Mapping for R5 Lower
  right back button"). The small Hold picker stays a popover on the card. Shown in a hidden run on
  Fedora.

Not built, and why:

- **Screenshot** as a system function: the shell has no screenshot action to offer (only the
  control channel's `/frame.png`, which is the shell's own frame, not the game's).
- **System functions on a single button** (R5 sending Quick settings): only a chord performs a shell
  action. It needs `ButtonOutput` to carry an `Action`, the game's button actions in `ChordSet`, and
  `PadChords` to perform them and keep that button from the shell's controls over a game; until then
  a button's picker has the first three tabs.
- **The Guide menu itself** as a chord's action: a Guide tap opens it; a chord's button actions are
  dropped by `ShortcutRouter::fromPad`. Quick settings opens the Guide menu on Volume.
- **A Guide chord sending keys or pad buttons**: a shell chord performs an action only, so its
  picker has System functions alone.

## Asked for

- The picker shows that there is more below; its choices are split into categories as tabs, the
  way Steam Input's picker has them.
- Tabs: Controller buttons, Keyboard keys, frequently used shortcuts, and system functions
  (screenshot, volume control and the like).
- Guide chords are set through the same configuration system as button mapping.
- (2026-12-08) The picker says plainly which button it is setting (not a bare "R5 →"), and is larger,
  with more choices visible at once.
- (2026-12-08) A picker over the card has the backdrop under it, over the card, as the topmost
  modal; its header reads "Mapping for <input>".

## The two gaps closed (2026-12-23)

Screenshot is an action (`app::Screenshots`: Gamescope's picture of the whole screen, into
Pictures/openSU), and a button's picker has the System functions tab, both listed above as not
built. Keys, pad buttons and clicks on a Guide chord came with
[332](disconnect-controller-shortcut.md). The Guide menu itself stays the Guide button's.
