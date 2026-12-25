---
id: 388
title: The game on the Ally acts as if it gets mouse clicks
status: resolved
created: 2026-12-20
---

# The game on the Ally acts as if it gets mouse clicks

Reported 2026-12-20 (the Ally, I Am Fish through the Steam client in isolated mode): the controls
started acting strangely, as if the game were receiving mouse clicks.

Found so far (2026-12-20, 0.7.2-385):

- openSU's log shows the stage pointer held and let go in bursts, up to about 90 times a minute
  (15:58, 16:05, 16:07 to 16:09 UTC), each pair 0.2 to 0.6 s apart: the game hides and shows its
  cursor that often, and `ShellApp::handlePointer` follows it (`stageLocksPointer`).
- openSU's own input device stayed `pad`, so no mouse or touch reached openSU's window.
- The virtual DualShock 4's touchpad reports no touch, and Steam has no layout of its own for the
  game.
- The Ally's global mapping puts gyro-as-mouse on R4 (M1, the right back button): while it is held,
  tilting the Ally moves the game's mouse, which would make the game show its cursor. It sends no
  clicks.

Not yet known: which device sends the mouse input the game sees. Next: log what the stage pointer
receives (moves, nudges, buttons) with its source during one burst.

The player, 2026-12-20: it began after a lag spike; M1's gyro mouse had worked in this game
before without trouble. On 0.7.2-403 the log shows the gyro mouse aiming (M1 seen held) at 16:15:03
for 0.16 s with nobody holding the Ally, the cursor flipping straight after.

Cause: `gamepad::EvdevDevice::read` (`src/gamepad/evdev_device.cpp`) passed the kernel's events
through and never handled `SYN_DROPPED`. A stall (a lag spike; the player suspects heat at 30 W)
lets a pad's kernel queue overflow, and an M1 release lost there left M1 held, so the gyro mouse
moved the game's mouse with nobody holding the Ally, and any other lost release stuck the same way.

Fix: after `SYN_DROPPED` the reader drops the incomplete stretch up to the next report and reads the
device's keys and axes again (`EvdevDevice::state`), logging "dropped events; its state was read
again". `tests/gamepad/evdev_resync_test` overflows a uinput pad's queue with the release among the
dropped events: the old reader passes `SYN_DROPPED` on and loses it, the new one ends released.
Proof in play: the next stall on the Ally logs the resync and leaves no button held.

Seen on the Ally 2026-12-25 (0.7.2-895 and 0.7.2-915): the stall while openSU starts overflowed the queues of
`ASUS ROG Ally Gamepad` and its motion sensors, and each logged "dropped events; its state was read again".
No burst of a flipping cursor has been reported since the fix. If one is, look for that line first.
