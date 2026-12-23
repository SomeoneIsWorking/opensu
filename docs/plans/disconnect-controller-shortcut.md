---
id: 332
title: Disconnect a controller from Quick Settings and a Guide chord
status: done
created: 2026-12-16
updated: 2026-12-23
---

# Disconnect a controller from Quick Settings and a Guide chord

The player, 2026-12-16, on Fedora: they should be able to add "disconnect controller" to Quick
Settings and to a Guide chord. Neither is possible today. The shortcut actions in
`src/input/shortcuts.hpp` have no disconnect, and Quick Settings has no such row.

## Design

- A new shortcut action, Disconnect controller, that disconnects the controller that pressed it.
  It can be bound to a Guide chord like the other actions.
- A Quick Settings row the player can add, which disconnects the controller that pressed it.
- It uses the same disconnect as the devices screen (one owner), and it is a disconnect the player
  chose, so no error toast (issue 330).

## More chord actions (2026-12-16)

The player asked why the chord mapping offers so few actions: Quick settings, volume, mute, the four
game actions, Devices, Home, Downloads, Keyboard and Guide to the game. A chord can only run an
action in `input::Action`, and each action was added one at a time with its own handler. The
design: anything the Guide menu or Quick Settings can do can also be put on a chord, taken from
those menus' own entries instead of a second list. That covers disconnect controller, screenshot,
switching between running games, the stage's FSR and fit, brightness and performance overlays.

The player, 2026-12-16: a Guide chord must offer every option that button mapping offers, as well
as the menu actions. The chord picker and the button-mapping picker share one list of what a press
can do (the mapping's targets plus the Guide and Quick Settings actions); neither keeps its own.
It works both ways (the player, 2026-12-16): button mapping also offers every chord action (Quick
settings, volume, game actions, Devices, Home, Downloads, Keyboard, Guide to the game, disconnect
controller, and the rest). Both pickers show the same complete list.
They are the same menu, too (the player, 2026-12-16): chord mapping and button mapping open one
picker screen, not two pickers with the same contents.

## Progress (2026-12-16)

Done: the Disconnect controller action (`input::Action::DisconnectController`), which a Guide chord
or key takes; a chord's pad is passed on (`PadChords::Result::sources`) and the Devices page
disconnects it (`DevicesController::disconnectPad`: over Bluetooth by the pad's address, or
through its Xbox adapter). Quick settings' Customize › Devices offers a Disconnect controller row,
which disconnects the pad that pressed it (`ControllerRoster::lastPressed`). No error toast follows
a disconnect the player chose (issue 330). Shown in a hidden run on Settings › Controls ›
Shortcuts; the disconnect itself needs a real pad.

Not done: one picker for chords and button mapping with one list of what a press can do. Today
`input::Action` (chords, keys) and the mapping's targets (`input::ButtonMap`, the mapping editor's
picker) are separate lists, and the Guide menu and Quick settings entries are rows of their own
controllers. One source would need a press target type that names a pad button, an action or a
menu entry, the Guide menu and Quick settings entries exposed by id from their owners, the mapping
store and shortcut settings file to keep it, and the two pickers replaced by one screen: a change
across `src/input`, the mapping editor, the shortcut settings and both menus, larger than this
pass.

## More actions (2026-12-23)

Brightness up and down, Screen off, Now playing, Game settings and Screenshot joined
`input::Action`, on chords, keys and mapped buttons alike.

A screenshot's name takes its time from `clock::localTime`; the first version's `localtime_r` does not exist on
Windows and broke that build.

## One picker (2026-12-23)

Global chords open the picker a game's chord has: controller buttons, keyboard keys, frequent
shortcuts, the mouse's buttons and the system functions (`MappingOffer::chordTargets`). An action is kept with the shell's
chords; buttons and keys are kept in the every-game mapping, so a chord held on Guide sends them to
any game, and only there. Giving a chord one takes the other away, and the card shows both.
A chord's click is held until its second button is let go
(`PadMouse`). `mapping_editor`, `button_map` and `pad_mouse` cover it. The gyro is no chord's: it needs
a button to hold.

FSR and picture fit are per-game settings, one chord away through Game settings.
