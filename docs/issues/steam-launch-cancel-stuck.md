# A Steam launch that does not start cannot be cancelled or closed

Reported 2026-12-03 (Fedora desktop, the user's own Painted Wall, pid 694304), a photo of the
launch card for Guacamelee! Super Turbo Championship Edition reading "Cancelling" with a moving
bar: "this is stuck", "And I can't close it no matter what I do", "It also couldn't launch
earlier".

## Observed

- 20:14:52 `steam -applaunch` exited 0; 20:15:23 "closed before it showed a window".
- 20:15:26 launched again; 20:15:30 Cancel; then "closing ... from a menu" nine times until
  20:16:30, when Painted Wall was closed and waited; 20:18:31 "Steam did not let go of Guacamelee!
  ... within 180s", force-closed.
- Steam's DevTools listed no pages that run (19:42:21), as in
  [steam-update-devtools-no-pages](steam-update-devtools-no-pages.md).

## Expected

The game starts. A launch that does not start can be cancelled at once, and the card closes.

## Cause

Not traced yet.
