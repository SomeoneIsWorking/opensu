# Vibration strength

The player, 2026-12-06 (Fedora desktop), relayed by the astrobot session, after an Xbox controller's
(xone, "Microsoft Xbox Controller") rumble was "a bit too heavy" in Astro Bot:

- "I realized, painted-wall doesn't have vibration strength so maybe we can add it"
- "I think it should be a part of painted-wall anyway"
- "Yeah, vibration strength that is also overridable using the standard layered config system in it
  would be nice"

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

## State

Recorded 2026-12-06; not started.
