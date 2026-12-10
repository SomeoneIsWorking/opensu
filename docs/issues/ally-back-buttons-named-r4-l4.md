---
id: 280
title: The Ally's M1 and M2 show as R4 and L4
status: investigating
created: 2026-12-10
updated: 2026-12-10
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

Still named L4/R4 on the Ally: the mapping editor's chord rows, its Hold row and the pick dialog for a
back button, which name buttons through `input::buttonLabel` and `input::glyphOf` (device-neutral).
The proper fix gives `input`'s naming the machine's back-button names, so every surface uses one
owner.
