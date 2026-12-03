# The window lets go of the pointer and holds it again on every finger event

Found 2026-12-03 (ROG Ally) tracing `issues/edge-guide-tap-over-hosted-game.md`.

## Status

Open.

## Observed

Tomba! on the stage (it hides its cursor, so the window holds the pointer): each injected finger
event logs `[shell] pointer let go` and, about 1 ms later, `[shell] pointer held`, and the frames
between the finger's events read as the mouse's (`PointerFrame::touch` false).

## Expected

A finger on the screen leaves the hold off until the mouse moves again; the hold does not flip per
event.

## Next

Trace `ShellApp::handlePointer`'s `holdPointer(locked && !window_->pointer().touch)` against what
`ShellWindow` makes of the hold's own event, which reads as the mouse's.
