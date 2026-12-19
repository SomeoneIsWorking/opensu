---
id: 317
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
- A service pad carries every feature its real pad has that a virtual pad can: gyro and
  accelerometer, rumble, lights and the rest (the player, 2026-12-18: the virtual pads were their
  ask, so that programs get openSU's calibration with nothing of the pad lost).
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
to a remote player) stays the shell's, applied to the service's pad (the design below). Proof:
`pads_proof sdl` lists exactly one pad with openSU running and a game open.

## Design: the shell takes the service's devices

Decided 2026-12-16 (through the coordinator), replacing the instruction channel first recorded:
the service hands the shell its open devices, so the shell's one `EvdevPads` keeps doing what it
does and each controller keeps one node, "openSU pad", in every state.

- Channel: a Unix stream socket, `/run/opensu-pads/session`. The service accepts a peer whose
  uid (`SO_PEERCRED`) is seat0's active user, one session at a time.
- Hand-over: for each controller the service sends, with `SCM_RIGHTS`, its open and grabbed
  physical evdev descriptor (read and write, for rumble), its motion and companion key
  descriptors, and the uinput descriptor of its service pad, each with the node and identity it
  stands for; then it stops reading and writing them. A controller that connects later is handed
  over as it is served; one that leaves is said to have left. The shell answers nothing but
  holding the socket open.
- The shell's `EvdevPads` opens a handed-over device from its descriptor instead of its path. The
  service pad is that controller's virtual pad: under Game it is the game's pad (the game's
  forward map, the chords, Guide to the shell alone, rest while blocked, the game's rumble at the
  game's strength); under Free and Away it plays the controller straight through with Guide and
  the back buttons; under Shell it rests. A remote player lent the first pad or seated in its
  place plays the service pad. `seatPad` and `keepVirtualPads` stay the shell's own pads, for
  players with no controller here; under a launch that reads the kept pads the controllers play
  kept pads in place of their service pads. Calibration applies once, on the side holding the
  descriptors, through the same settings code.
- When the socket closes (the shell ended or was killed) the service takes its own descriptors
  up again: the grabs belong to the open files, so none is lost, and no node is made or removed.
- A game openSU holds is kept to the service pads' Xbox id.
- Proof: `pads_proof sdl` lists exactly one pad per controller with openSU running and a game
  open; the shell killed by PID, the service resumes with the grab held and no second node.


## Design

- `opensu-pads` (`src/pad_service/`) is the service: a systemd system unit,
  `packaging/systemd/opensu-pads.service`, which opensu-os installs as
  `/usr/lib/systemd/system/opensu-pads.service`, wanted by `multi-user.target`, restarted always.
  It runs as root, so it reads the pads the session's user cannot. Its directory
  `/run/opensu-pads` (the unit's `RuntimeDirectory`, 0755) holds its lock `pads.lock` and the
  session socket `session`. It is built by the shell's tree for coverage, never installed there,
  and by `OPENSU_PRODUCT=os`, which builds opensu-os's programs alone (`opensu-input-method` and
  `opensu-pads`) and alone installs them, the unit and the udev rule.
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
- Ids: every virtual pad a controller plays, the service's and the shell's, takes the first of the
  Xbox 360 (045e:028e), Xbox One S (045e:02ea) and Xbox Series (045e:0b12) ids that no connected
  pad carries, the service's pads and the physical pads they stand for included. The pads kept for
  Isolated Steam's sandbox (`keepVirtualPads`) take the last free id apart from that one
  (`VirtualPad::keptBeside`), kept while they live. A game openSU holds is told to see only the
  played pads' id, so it sees one pad per controller (issue 369); a launch through the Steam
  client (`library::startsThroughSteam`, `KeptPads::Read`) and Big Picture read the kept pads,
  which the controllers and guests' seats then play. The Ally's own pad is 045e:028e (issue 314).
- Settings: the service follows the user of seat0's active session through logind
  (`pad_service::SeatUser`) and reads that user's openSU settings folder, at start, when the seat's
  user changes and whenever `settings.json` or `game-settings.json` is replaced (inotify; while the
  folder is missing, its parent is watched for it). Calibrations and Hall correction come from
  `settings.json` through the shell's parser (`settings/pad_calibration_setting`); Vibration
  strength is the global layer of `game-settings.json` (`settings::resolveRumble`). With no one at
  the seat the pads take the defaults.
- The ROG Ally (RC71L): opensu-os's kernel driver `asus-ally-pad` (opensu-os plan 25) presents
  its pad, both buttons beside the screen (Guide `BTN_MODE`, quick settings `KEY_PROG1`, Guide's
  long press `KEY_PROG2`), M1 and M2 (`BTN_GRIPR`, `BTN_GRIPL`) and the gyro (a motion node sharing
  the pad's unique id) as one pad. The service serves it like any pad, so the menus and the
  calibration apply to it, and its service pad is an Xbox pad with a motion node of its own: both
  carry the service pad's phys as their unique id (uinput's `UI_SET_UNIQ`, which opensu-os's kernel
  adds), so SDL pairs them and games read the gyro through openSU's pad (plan 337,
  `EvdevPads::motionBeside`, `VirtualPad`'s motion). The Ally's own pad and motion node are
  opensu-pads' alone; the image gives `uaccess` to the service pad's motion node instead
  (`device::wholeHandheldPad`, `EvdevDevice::wholeHandheld`). With it, openSU merges no companion
  devices: no Config device, no N-KEY keyboard grab, no remap files.
- Hot-plug: `EvdevPads` watches the input directory; a pad that appears is grabbed and served, one
  that leaves takes its service pad with it.
- The shell: while `/run/opensu-pads/pads.lock` is held (flock), the shell opens neither the
  gamepads the service serves nor the service pads; it borrows them through the session above.
  The shell's own virtual pads (kept pads, a guest's seat) carry openSU's mark, which the service
  skips, so nothing loops.
- Rumble: a service Xbox pad takes FF_GAIN; a program's gain on it is the strength it plays at.
  The service sets its pads' gain to the global Vibration strength, so a program outside openSU
  rumbles at it. While the shell borrows a controller it answers the service pad's motors itself
  and plays a game's rumble at the game's strength on the motors the service opened for it.
- Without the service (another distro) no lock is held and openSU reads the physical pads as
  before.

## Acceptance

- A game started from openSU on the Ally lists exactly one pad per physical controller in SDL's
  pad list, with and without the service.
- A program outside openSU on opensu-os sees only "openSU pad" for each controller.
- The Ally's left button opens openSU's Guide menu, its right button the Quick menu, in openSU and
  in a game; a program outside openSU sees Guide. M1 and M2 are R4 and L4.
- A calibrated stick rests at centre in a program outside openSU and in openSU's games, without
  being calibrated twice.

## Progress

- Built: the system service, the udev classifier and rule, the seat user's settings with
  Vibration strength, the hand-over session (the shell
  borrowing every controller, driving its service pad under each claim, the service taking them
  up again when the shell ends), the id choice (`tests/gamepad/pads_test` `theServiceServesEveryProgram` and
  `theServiceTakesAPadOnceFree`, `pad_rumble_test`, `rumble_gain_test`).
- 2026-12-17: the Ally's companion devices replaced by opensu-os's `asus-ally-pad` driver, which
  the service leaves to every program (`pad_translator_test` `theAllysOwnButtons`,
  `aGuideLongPressHoldsGuideForTheNextButton`).
- Shown on the Ally on 2026-12-16 (opensu-os ee56790, openSU 34fef307): the service runs at boot,
  the X-Box 360 pad carries `OPENSU_PADS_SERVED=1` with no ACL for the seat's user, who cannot
  open it, and SDL lists one pad, "openSU pad" 045e:02ea, without openSU, with openSU (which logs
  borrowing the controllers) and with a built-in core's game running. With the shell killed by PID,
  the service takes the controllers up again within 2 s, the real pad stays grabbed, the service
  pad keeps its node and SDL still lists one pad.
- That pass showed opensu-retro taking the shell's part: its pads defaulted to the service's
  directory, so it asked for the session each second and skipped the service pad, leaving the
  game no pad. Only the shell's pads (`PadOwner::padsFor`) name the directory now; any other
  reader reads the service pad as a pad (`pads_test`). On the Ally (openSU 7fe77246) SFIII 3rd Strike
  on FBNeo connects "openSU pad" while openSU holds the controllers, and the service refuses no
  session.

## Open

- A session stays with the user who opened it when another user takes the seat, until it closes.

- A wheel or flight stick the service does not serve keeps its `uaccess` and is read directly.
