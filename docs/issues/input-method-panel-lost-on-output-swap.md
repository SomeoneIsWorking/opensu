---
id: 305
title: The input method's panel vanishes when its output is swapped for another
status: resolved
symptom: after the screen the keyboard is on goes away and another takes its place (a dock unplugged), KWin says the keyboard is up but nothing is drawn
state_items: []
tags: [keyboard, input-method, wayland]
created: 2026-12-15
updated: 2026-12-15
---

# The input method's panel vanishes when its output is swapped for another

Found 2026-12-15 by the opensu-os agent in its image (nested KWin with two outputs at 1920x1080):
with output 2 off the panel was 1920x216; after output 2 was turned on at scale 1.5 and output 1
off, KWin reported the virtual keyboard visible and active, but nothing was drawn, and the log
said "the output's size is unknown: Invalid display" and "1.5 pixels per dp on 0x0".

Cause: `src/input_method/keyboard_panel.cpp` `KeyboardPanel::fit` and `outputPixels` asked SDL for
the bounds of the display the window was on, a display that had gone; and
`InputMethodLink::dock` had docked the panel on the first `wl_output` for good.

Fix: `InputMethodLink` follows the outputs as they come and go, each with its logical size from
xdg-output, and docks the panel again on the first one left when the docked one goes; the panel
refits from that size when it changes. Shown in a nested KWin (`scratch` swap of the same two
outputs): "the panel is 1280x144 on a 1280x720 output" after the swap, the panel drawn at the
bottom of the 1.5-scale output and the pad typing "bi" into the field.
