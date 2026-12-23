---
id: 280
title: The Ally's M1 and M2 show as R4 and L4
status: investigating
created: 2026-12-10
updated: 2026-12-23
---

# The Ally's M1 and M2 show as R4 and L4

Reported 2026-12-10 (Fedora, about the ROG Ally): pressing M1 still shows R4 and M2 shows L4. The
player's openSU on the Ally was on Devices › Controllers.

Cause: the Ally's names (`gamepad::allyBackButtons`) were handed to the mapping editor alone;
`app/devices_controller.cpp` `heldText` named a held button with `gamepad::prompt`, which knows only
L4 and R4.

## Fix (2026-12-10)

`ShellApp::backButtons_` picks this machine's back-button names once (`device::rogAlly`) and gives
them to both the mapping editor and Devices (`DevicesController::Services::backButtons`), whose
held-button line uses them; `devices_controller_test` presses R4 with the Ally's names and reads
M1. Not yet seen on the Ally: it needs M1 pressed there.

The naming owner takes the names too (2026-12-10): `input::buttonLabel`, `input::glyphOf`,
`input::describe` (a chord, a pad output) and `app::glyphsOf` take the machine's `input::BackNames`.
The mapping editor's board, chord rows, Hold row and Hold picker, the picker's heading, the
`ShortcutEditor`'s toasts and the long-hold chord hint over a game pass `ShellApp::backButtons_`.
`mapping_editor_test` (`anAllyNamesItsTwoBackButtons`) maps M1 + A and holds Guide chords on M1
with the Ally's names. Not yet seen on the Ally (offline when this landed): Settings › Controls ›
Guide chords, Hold on M1, should read M1 everywhere.

## Seen on the Ally (2026-12-23)

The Global chords card in a hidden run on the Ally names the two M1 and M2.

Left: M1 pressed on the Ally with Devices › Controllers open; its line should say M1.
