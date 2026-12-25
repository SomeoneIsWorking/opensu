---
id: 229
title: Vibration strength
status: in-progress
created: 2026-12-06
---

# Vibration strength

The player, 2026-12-06 (Fedora desktop), relayed by the astrobot session, after an Xbox controller's
(xone, "Microsoft Xbox Controller") rumble was a bit too strong in Astro Bot:

- openSU has no vibration strength, so it could be added;
- it belongs in openSU anyway;
- a vibration strength that the usual layered config can also override would be good.

- The controller should work the same in both modes (2026-12-06, Fedora desktop, on hearing
  that games in session mode get no rumble through the virtual pads)
- "you can add it to the helper but I was more thinking of we can just soft attune it over the
  virtual pad" (2026-12-06, on hearing that InputPlumber ignores the gain on the Ally and that the
  root helper could set it on the Ally's own pad)

## Design

- One setting, Vibration strength, in openSU's layered settings: a global default, overridden
  per game and per controller where the layers allow; no separate setting beside them.
- It applies to every game openSU launches.
- A way that reaches any game (astrobot's finding, proven on Fedora on the Xbox pad's event node):
  every evdev pad on ff-memless (xone, xpad, hid-playstation and others) lists `FF_GAIN` in
  `/sys/class/input/eventN/device/capabilities/ff`, and one `input_event` {`EV_FF`, `FF_GAIN`,
  0..0xFFFF} written to the pad's event node scales all its rumble. The player has the node through
  the uaccess ACL, so no root. The gain resets when the pad reconnects, so it is applied again on
  connect and at each launch.
- Astro Bot's own in-game option was dropped so this setting is the one owner.

- Grabbed pads have no rumble at all: while openSU holds the pads for a game (`Claim::Game`,
  session mode), the game reads openSU's virtual pad (`gamepad::VirtualPad`: a uinput Xbox
  360 pad or a uhid DualShock 4), and neither carries force feedback. So the virtual pad takes the
  game's rumble (uinput `EV_FF`/`FF_RUMBLE` uploads and plays; the DualShock 4's output reports) and
  plays it on the real pad at the strength; a game that reads the real pad gets `FF_GAIN` on it.

## State

- Built 2026-12-06: Controls › Vibration strength (a slider, 0 to 100%, every layer: Global,
  console, game) and the gain on every pad openSU reads, applied at start, at each launch, at
  a game's end and on each change. Not yet felt: whether a game's rumble is weaker on the player's
  Xbox pad (Fedora).
- Built and shown 2026-12-06 (ROG Ally): rumble through the virtual pads. The virtual Xbox 360 pad
  lists `FF_RUMBLE` and answers the game's uploads and erases; the virtual DualShock 4's output
  report 5 carries its motors; `EvdevPads` plays the newest on the pad driving it, scaled to the
  strength, while that pad's own gain stays full so the strength applies once. Shown with Tomba!
  Classic Collection held: an effect a game uploads to `opensu virtual pad` (strong 0xc000, weak
  0x6000, 1.5 s) reached InputPlumber's pad and the Ally's motors (`event8`, `hidraw2`) and stopped
  after 1.5 s; with the game's layer at 50% it arrived as 24575/12287. `pad_rumble_test` covers the
  game's effect on both virtual pads and a pad's motors playing it.
- InputPlumber ignores `FF_GAIN` ([issue](../issues/inputplumber-ignores-rumble-gain.md)), so on the
  Ally a game reading the pad itself (desktop mode) keeps full strength.
- `pads_test` fails on the Ally at its own setup ("the test's node appears": InputPlumber takes
  new pad nodes there); not checked against `main` on the Ally.
- No per-controller layer exists in the layered settings.
- Built 2026-12-25: a built-in core's rumble (libretro's rumble interface) plays on the pad its port was last played
  with, at the player's strength, and rests under the Guide, out of sight and after the game. The runner's pads
  reader also wrote full strength to each pad as it connected, over the player's; a reader that is not told a
  strength now leaves it alone. Tested against kernel pads (`pad_rumble`) and a stand-in core (`retro_core`,
  `retro_core_rumble`). Not yet felt with a real core and pad.
- A hosted core on Android plays none yet: the shell reads the pads there.
- Next: the gain on the Ally's own pad through the root helper; rumble for a hosted core on Android.
