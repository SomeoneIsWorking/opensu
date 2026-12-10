---
id: 271
title: The shell draws a frame only when something it shows changed
status: open
created: 2026-12-09
updated: 2026-12-10
---

# The shell draws a frame only when something it shows changed

From issue 270: an idle home screen costs a quarter of a core on Fedora because the frame loop
redraws the whole shell every display refresh. The fedora agent's statement of the goal
(2026-12-09): "an idle home screen should draw nothing and wake for nothing".

Design:

- The frame loop asks one owner whether the next frame differs from the last one presented. It
  differs when any of these happened since that frame: an input event or a control-channel probe;
  a screen pushed, popped or rebuilt; anything animating (tile motion, focus ring, transitions,
  toasts, the volume card, a theme's moving background); artwork, covers or the catalog changed;
  a stage or remote picture arrived; the window resized or was exposed; the clock in the chrome
  ticked over a minute.
- Each animated thing says whether it is still moving (`settled()`, as `ui::TileMotion` already
  does); gpu2d's widgets report the same through the navigator.
- When nothing changed, the loop presents nothing and waits on the next event, timer or picture
  with a timeout, rather than spinning at the display's rate; services that poll keep their own
  periods.
- Proof: the main thread's user instructions over 10 s idle on the home screen, by the same
  recipe as issue 270, fall from about 21.3 G to near zero; every animation still runs smoothly
  in a real-time walk, and the shell wakes at once for input and for a game's picture.

It changes the frame loop, every animated widget and gpu2d's navigator, so it lands in steps:
the signal and the loop first, behind every source listed above, then the waiting.

Found 2026-12-09: the home screen is never still by design. The selected tile's ring turns once
every 5.6 s for as long as it is shown (`ui::motion::ringAngleDegrees`, iiSU's look), so the
home screen changes every frame even with no input. Drawing nothing when idle needs the ring to
stop turning after a while without input; keeping it turning leaves the cheaper route, where the
still layers are drawn once into the scene texture and each frame draws only the ring over them.
Which one is the player's call.

The player, 2026-12-09 (Fedora), asked "Ring stops when idle" or "Ring always turns": neither, neither; just
fix the performance. So the ring keeps turning and the cost goes: the still layers are drawn once
and kept, and a frame where only the ring moved draws only the ring over them; a screen with
nothing moving draws nothing.

The player, 2026-12-10 (Fedora), relayed by the fedora agent: it kept insisting there was no
performance issue, then start it.
