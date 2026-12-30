---
id: 635
title: A Windows message box inside openSU's window on the Mac takes no clicks
status: investigating
symptom: the OK of Java's "Unable to access jarfile" box, shown when Slay the Spire's Windows version failed to start, can't be clicked
state_items: [S067]
tags: [mac, wine, embed, input]
created: 2026-12-29
updated: 2026-12-30
---

# A Windows message box inside openSU's window on the Mac takes no clicks

Reported 2026-12-29 on the Mac with a picture: the box (316x84) is the only window of the game and fills the width of openSU's; pressing
its OK does nothing.

## Cause

Most likely a tap on the trackpad (tap to click is on there): `game_overlay_layer_host.mm` sent the buttons `NSEvent.pressedMouseButtons`
names, which are the ones held at that moment and not the event's. A tap's press and release arrive together, so its press already read
as no button, and Wine got a move. Measured on the Mac with Java's box in a hidden run through the embed socket: a press and release with
no pause between them closed it 6 of 6 times, cold and warm, at two window sizes and with both Wine builds; the same tap sent with no
button did nothing.

## Fix

`CocoaHeldButtons` follows the held buttons from the events themselves, so a press is a press however soon its release comes. A plain
move clears it, and so does the overlay taking the pointer back. Test `cocoa_held_buttons`.

To see: a real tap on such a box in the shell's window.
