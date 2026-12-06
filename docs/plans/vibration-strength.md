# Vibration strength

The player, 2026-12-06 (Fedora desktop), relayed by the astrobot session, after an Xbox controller's
(xone, "Microsoft Xbox Controller") rumble was "a bit too heavy" in Astro Bot:

- "I realized, painted-wall doesn't have vibration strength so maybe we can add it"
- "I think it should be a part of painted-wall anyway"
- "Yeah, vibration strength that is also overridable using the standard layered config system in it
  would be nice"

- "I think controller should work the same for both modes" (2026-12-06, Fedora desktop, on hearing
  that games in session mode get no rumble through the virtual pads)

## Design

- One setting, Vibration strength, in Painted Wall's layered settings: a global default, overridden
  per game and per controller where the layers allow; no separate setting beside them.
- It applies to every game Painted Wall launches.
- A way that reaches any game (astrobot's finding, proven on Fedora on the Xbox pad's event node):
  every evdev pad on ff-memless (xone, xpad, hid-playstation and others) lists `FF_GAIN` in
  `/sys/class/input/eventN/device/capabilities/ff`, and one `input_event` {`EV_FF`, `FF_GAIN`,
  0..0xFFFF} written to the pad's event node scales all its rumble. The player has the node through
  the uaccess ACL, so no root. The gain resets when the pad reconnects, so it is applied again on
  connect and at each launch.
- Astro Bot's own in-game option was dropped so this setting is the one owner.

- Grabbed pads have no rumble at all: while Painted Wall holds the pads for a game (`Claim::Game`,
  session mode), the game reads Painted Wall's virtual pad (`gamepad::VirtualPad`: a uinput Xbox
  360 pad or a uhid DualShock 4), and neither carries force feedback. So the virtual pad takes the
  game's rumble (uinput `EV_FF`/`FF_RUMBLE` uploads and plays; the DualShock 4's output reports) and
  plays it on the real pad at the strength; a game that reads the real pad gets `FF_GAIN` on it.

## State

- Built 2026-12-06: Controls › Vibration strength (a slider, 0 to 100%, every layer: Global,
  console, game) and the gain on every pad Painted Wall reads, applied at start, at each launch, at
  a game's end and on each change. On the Ally, Painted Wall wrote it to InputPlumber's Xbox Elite
  pad (`event18`, `FF_GAIN` listed) without a refusal. Not yet felt: whether a game's rumble is
  weaker on the player's Xbox pad (Fedora) and on the Ally through InputPlumber.
- `pads_test` fails on the Ally at its own setup ("the test's node appears": InputPlumber takes
  new pad nodes there); not checked against `main` on the Ally.
- No per-controller layer exists in the layered settings.
- Next: rumble through the virtual pads for grabbed pads (session mode), and the built-in cores'
  rumble interface.
