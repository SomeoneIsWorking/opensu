---
id: 178
title: The Ally's gyro as the gyro in emulators
status: in-progress
created: 2026-12-03
---

# The Ally's gyro as the gyro in emulators

Asked 2026-12-03 (ROG Ally): the Ally's own gyro working as gyro in emulators such as Eden and Ryujinx

## Status

In progress. Since 2026-12-17 the Ally's openSU pad carries its gyro and accelerometer, which SDL
lists as one pad with motion (plan [ally-gyro-in-games](ally-gyro-in-games.md)). Not yet seen in Eden,
Ryujinx or another emulator.

2026-12-25: Eden's settings on the Ally had no motion source at all (`player_0_motionleft=[empty]`): openSU bound the
buttons and sticks to its pad at every launch and left the motion out. `library::yuzuLaunchSettings` now binds both
hands' motion to the first pad when that pad has sensors (`HeldPads::motion`), and takes the binding away when it has
none, as a controller read from a pad without sensors would be in free fall. A source the player set up (a phone) stays.
Ryujinx takes motion from the pad by default, which openSU leaves on.

Left: a Switch game turned by the Ally in either emulator.

## Asked for

- The Ally's built-in gyro reaches emulators as a controller's motion sensor, so Eden and Ryujinx
  (and others that take gyro) can use it.
