---
id: 315
title: One pad service gives the whole OS openSU's calibrated pads
status: in-progress
created: 2026-12-16
---

# One pad service gives the whole OS openSU's calibrated pads

Asked for 2026-12-16 (ROG Ally, Fedora; through the coordinator, after
[issue 314](../issues/ally-guide-button-dead.md)): every program on the machine, not only openSU's
games, should see the Ally's Guide button and should get the calibrated virtual pads.

## To build

- An openSU pad service owns the physical pads for the whole OS: grabbed, so no other program reads
  them.
- It applies the player's calibration and Hall correction from openSU's settings.
- It merges the Ally Config device's keys into the Ally's pad: the left button is Guide, the right
  button the quick menu.
- It gives every program calibrated virtual pads whose rumble and lights still work.
- openSU's shell and every other program read those pads. openSU never applies the calibration a
  second time, and its own virtual pads for a game never loop back onto the service's pads.
- Without the service (another distro) openSU works as it does today.

Decided 2026-12-16 (through the coordinator, after the first build):

- The real pads are hidden from the session's programs: outside openSU, a program listing a silent
  real pad beside its service pad is not acceptable. opensu-pads becomes a system service, and
  opensu-os's udev rules keep the session's user away from the real pads, the Ally Config device
  and the N-KEY keyboard that carries M1 and M2; only the service pads get `uaccess`. Steam and SDL
  see exactly one pad per controller, across wakes and hot-plugs.
- The service reads the M1 and M2 keyboard device too.
- Vibration strength applies in the service itself, not only while openSU runs.
- The opensu-os side (the product rename, the binary, the unit and the udev rules) is built and
  staged with this work, and proved on the Ally: a game openSU starts lists one pad, a program
  outside openSU sees only "openSU pad", and the two buttons give Guide and the quick menu as evdev
  events.

Decided 2026-12-16 (through the coordinator, after the Ally pass was planned): one pad per
controller holds for openSU's games too. While the service runs, the shell makes no virtual pad of
its own for a controller (the resting "opensu virtual pad" an outside program lists today goes);
the service's pad is the game's pad. What the shell does with its virtual pads today (Guide and
chord gating, resting them while a menu is up, the game's forward map, rumble gain, lending a pad
to a remote player) becomes instructions to the service over a local control channel. Proof:
`pads_proof sdl` lists exactly one pad with openSU running and a game open.

## Design: the shell drives the service (to build)

- Channel: the service listens with `lucent::http::Server` on loopback and writes its port to
  `/run/opensu-pads/control.port`. Every request carries the seat user's token, which the service
  writes to `/run/opensu-pads/token-<uid>` (owned by that user, 0600) for the seat's active user and
  replaces when the seat's user changes; another user's request is refused. The shell opens one
  session as a WebSocket (`/session`, Lucent's `websocket.h`): the service sends it every pad's
  events, connections, axes and batteries as `EvdevPads` produces them; the shell sends it the
  claim and its instructions. One session at a time; a session that closes is a shell that
  ended, and the service's pads go back to serving every program.
- The shell's `PadSource` while the service's lock is held is `gamepad::ServicePads`, the
  channel's client: `takeEvents`, `connected`, `axes` and `battery` from the session's feed;
  `hold`, `release`, `claim`, `setBlocked`, `setChords`, `setWiiPointerRange`,
  `setRumbleStrength` and `rumble` sent as instructions; `setCalibrations` sent too, so the
  service applies the shell's calibrations at once rather than waiting for the file. `hold`
  returns the environment that keeps the game to the service pads' Xbox id. The shell no longer
  reads the service pads' nodes or the published axes file.
- The service applies a session's instructions to the same `EvdevPads` it serves with: its pads
  are the game's virtual pads. Free: each service pad plays its controller with Guide and the
  back buttons (as now). Shell: the service pads rest, so no program sees openSU's menu input.
  Game: the game's forward map and the bound chords apply, Guide reaches the shell alone, and the
  pads rest while blocked. Away: they play their controllers, as Free, for the window that has
  the focus. A game's rumble on a service pad plays at the game's strength, set by the shell.
- Remote players: `lendPad` and `takeSeat` move the first controller's service pad to a guest's
  input, sent over the session as pad events the service writes to that pad; `seatPad` and
  `keepVirtualPads` (Isolated Steam's fixed pads) stay pads of the shell's own for players with no
  controller here, which are not controllers' duplicates.
- DolphinBar slots and Wii Remotes are read by the service (as root it opens the bars' hidraw
  nodes), so the shell needs no hidraw access to them.
- Without the service, or while its lock is not held, `EvdevPads` stays the shell's source as
  today.

## Design

- `opensu-pads` (`src/pad_service/`) is the service: a systemd system unit,
  `packaging/systemd/opensu-pads.service`, which opensu-os installs as
  `/usr/lib/systemd/system/opensu-pads.service`, wanted by `multi-user.target`, restarted always.
  It runs as root, so it reads the pads the session's user cannot. Its directory
  `/run/opensu-pads` (the unit's `RuntimeDirectory`, 0755) holds its lock `pads.lock` and each
  pad's published raw axes. It is built by the shell's tree and by `OPENSU_PRODUCT=os`, which
  builds opensu-os's programs alone (`opensu-input-method` and `opensu-pads`) and installs the unit
  and the udev rule with them.
- Hiding the real pads: opensu-os's rule `packaging/udev/72-opensu-pads.rules` asks
  `opensu-pads --udev <node>` of every joystick event and js node, after 70-uaccess tags it and
  before 73-seat-late grants the tag; the classifier says `OPENSU_PADS_SERVED=1` for a pad the
  service serves (`EvdevDevice::servedAt`, the same `servable` test the service uses), and the rule
  takes its `uaccess` tag away. The service's own pads and openSU's are never classed served, so
  they keep `uaccess`. The Ally Config device and the N-KEY keyboard are no joysticks and never had
  `uaccess`; the compositor's logind access to the keyboard reads nothing while the service grabs
  it. hidraw nodes stay root's (opensu-os grants none for pads). The rule runs on every add, so a
  pad that comes back after a wake or a hot-plug is hidden again.
- It is `gamepad::EvdevPads` in its service role: every gamepad but a Wii Remote's parts and
  openSU's own pads is grabbed and given a live virtual pad with no mapping, as a held game's pads
  are. The service's translator forwards Guide and the back buttons and has no Start and Select
  stand-in or chords; those stay the shell's. A service pad is an Xbox pad, or a DualShock 4 for a
  pad with motion sensors, named "openSU pad", with the phys `opensu/pads/<node>` naming the
  physical node it stands for. A pad another reader holds is tried again once a second.
- Ids: every virtual pad, the service's and the shell's, takes the first of the Xbox 360
  (045e:028e), Xbox One S (045e:02ea) and Xbox Series (045e:0b12) ids that no connected pad
  carries, the service's pads and the physical pads they stand for included. A game openSU holds
  is told to see only the shell's id (the Ally's own pad is 045e:028e, issue 314). The shell keeps
  the id it picked while its pads are kept.
- Settings: the service follows the user of seat0's active session through logind
  (`pad_service::SeatUser`) and reads that user's openSU settings folder, at start, when the seat's
  user changes and whenever `settings.json` or `game-settings.json` is replaced (inotify; while the
  folder is missing, its parent is watched for it). Calibrations and Hall correction come from
  `settings.json` through the shell's parser (`settings/pad_calibration_setting`); Vibration
  strength is the global layer of `game-settings.json` (`settings::resolveRumble`). With no one at
  the seat the pads take the defaults.
- The Ally's two buttons: a handheld's companion key device (`device::companionKeys`: "ASUS ROG
  Ally Config", 0b05:1abe) is opened and grabbed beside the pads, and its keys are fed to the
  built-in pad's translator as presses: `KEY_F16` is a Guide tap, `KEY_PROG1` a Guide + A tap (the
  quick menu's chord, in openSU and in Steam), each step 80 ms apart as the driver plays its own
  Guide + A. The Ally X carries the same keys on its pad, which are read the same way. The
  built-in pad is the one on a fixed USB port (sysfs `removable`); without one, the first pad.
- M1 and M2: hid_asus_ally sends them as keys no driver maps. The service has the MCU send them as
  `KEY_F14` (M1) and `KEY_F15` (M2) through the driver's `btn_m1/remap`, `btn_m2/remap` and
  `apply_all` beside the Config device (`device::mapBackButtons`), each time it opens the device,
  so a wake that resets the MCU is answered. The N-KEY keyboard ("ASUSTeK Computer Inc. N-KEY
  Device") that carries them is a companion too: grabbed, M1 held as L4 and M2 as R4 on the
  built-in pad for as long as they are down, and its other keys sent on through a virtual keyboard
  so the desktop still gets them.
- Hot-plug: `EvdevPads` watches the input directory; a pad that appears is grabbed and served, one
  that leaves takes its service pad with it, and a companion device that appears after a wake is
  opened then.
- The shell: while `/run/opensu-pads/pads.lock` is held (flock), the shell does not open the
  gamepads the service serves; it reads the service pads instead, each linked to its physical node
  for the pad's name, unique id, ids and calibration key (read from sysfs, since the node is
  root's) and raw axes, which the service publishes for each pad as `<node>.axes` in its directory
  (shared memory under a sequence count, `gamepad::ServedAxesWriter`), so the calibration screen
  measures what the service calibrates. The shell gives a service pad no calibration of its own,
  and holds and maps it for a game as it does any pad; the shell's own virtual pads carry openSU's
  mark, which the service skips, so nothing loops.
- Rumble: a service Xbox pad takes FF_GAIN; a program's gain on it is the strength it plays at.
  The service sets its pads' gain to the global Vibration strength, so a program outside openSU
  rumbles at it; the shell sets the gain of the pads its game drives to the game's own strength
  and sends the game's rumble on unscaled, so it applies once. A DualShock 4 service pad's gain is
  applied by the kernel.
- Without the service (another distro) no lock is held and openSU reads the physical pads as
  before.

## Acceptance

- A game started from openSU on the Ally lists exactly one pad per physical controller in SDL's
  pad list, with and without the service.
- A program outside openSU on opensu-os sees only "openSU pad" for each controller.
- The Ally's left button opens openSU's Guide menu, its right button the Quick menu, in openSU and
  in a game; a program outside openSU sees Guide. M1 and M2 are L4 and R4.
- A calibrated stick rests at centre in a program outside openSU and in openSU's games, without
  being calibrated twice.

## Progress

- Built: the system service, the udev classifier and rule, the published axes, the seat user's
  settings with Vibration strength, M1 and M2, the companion's key forwarding, the shell's
  service-pad reading, the id choice (`tests/gamepad/pads_test` `theServiceServesEveryProgram` and
  `theServiceTakesAPadOnceFree`, `handheld_buttons_test`, `pad_rumble_test`, `rumble_gain_test`).
- To prove: the Ally once opensu-os installs the unit and the rule.

## Open

- The control channel and `ServicePads` are to build; until then openSU's games see the service
  pad and the shell's virtual pad (two pads per controller outside openSU's filter).

- Which of M1 and M2 is the left one is not confirmed on the device.
- The second press of the same Ally button may not reach evdev (issue 314); if seen, the fix is
  the driver reporting each press's release.
- A wheel or flight stick the service does not serve keeps its `uaccess` and is read directly.
