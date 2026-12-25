---
id: 61
title: Touch controls that step aside for a controller
status: done
created: 2026-11-07
---

# Touch controls that step aside for a controller

Requested 2026-11-07: touch controls hidden while a controller is used, switching dynamically, as an option on by default.

## What it does

- While a game runs, the on-screen controls hide the moment a controller is used and come back the
  moment the screen is touched again, without a restart or a menu.
- A Touch controls setting, at every layer: Dynamic (default), Always, Never.

## Order

Steps 1 to 3 are built (`retro/runner_app` keeps an `input::LastDevice`, `runner_touch::touchWanted`,
`touch.show` in `settings/video_settings`); step 4 was shown on the tablet on 2026-12-25:
a virtual pad's button hid every control in a running game and a tap brought them all back.

1. The runner knows which device gave the latest real input: `src/input/last_device` already
   answers that for the shell; the runner's own input (`retro/presenter` `WindowInput`) reports
   pad and finger events to the same rule.
2. `retro/runner_touch` shows or hides its layer from that, held fingers released when it hides.
3. The setting in the layered editor's touch section, read by the runner from its launch options.
4. Proof on a device: a game with touch controls showing, a pad button press hides them, a tap
   brings them back.
