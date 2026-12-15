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

## Design

- `opensu-pads` (`src/pad_service/`) is the service: a systemd user unit,
  `packaging/systemd/opensu-pads.service`, which opensu-os installs as
  `/usr/lib/systemd/user/opensu-pads.service`, wanted by `default.target`, restarted on failure.
  It is built by the shell's tree and by `OPENSU_PRODUCT=os`, which builds opensu-os's programs
  alone (`opensu-input-method` and `opensu-pads`, formerly the `input-method` product).
- It is `gamepad::EvdevPads` in its service role: every gamepad but a Wii Remote's parts and
  openSU's own pads is grabbed and given a live virtual pad with no mapping, as a held game's pads
  are. The service's translator forwards Guide and the back buttons and has no Start and Select
  stand-in or chords; those stay the shell's. A service pad is an Xbox pad, or a DualShock 4 for a
  pad with motion sensors, named "openSU pad", with the phys `opensu/pads/<node>` naming the
  physical node it stands for.
- Ids: every virtual pad, the service's and the shell's, takes the first of the Xbox 360
  (045e:028e), Xbox One S (045e:02ea) and Xbox Series (045e:0b12) ids that no connected pad
  carries, the service's pads and the physical pads they stand for included. A game openSU holds
  is told to see only the shell's id, so it never also sees a physical pad or a service pad (the
  Ally's own pad is 045e:028e, issue 314). The shell keeps the id it picked while its pads are
  kept.
- Calibration and Hall correction: the service reads `padCalibrations` from `settings.json` at
  start and again whenever the file is replaced (inotify on the config directory), through the
  same parser the shell's settings use (`settings/pad_calibration_setting`).
- The Ally's two buttons: a handheld's companion key device (`device::companionKeys`: "ASUS ROG
  Ally Config", 0b05:1abe) is opened and grabbed beside the pads, and its keys are fed to the
  built-in pad's translator as presses: `KEY_F16` is a Guide tap, `KEY_PROG1` a Guide + A tap (the
  quick menu's chord, in openSU and in Steam), each step 80 ms apart as the driver plays its own
  Guide + A. The Ally X carries the same keys on its pad, which are read the same way. The
  built-in pad is the one on a fixed USB port (sysfs `removable`); without one, the first pad, so
  the buttons still answer with the Ally's own pad missing.
- Hot-plug: `EvdevPads` already watches the input directory; a pad that appears is grabbed and
  served, one that leaves takes its service pad with it, and a companion device that appears after
  a wake is opened then.
- The shell: `<runtimeDir>/pads.lock` is held (flock) while the service runs. While it is, the
  shell does not open the gamepads the service serves; it reads the service pads instead, each
  linked to its physical node for the pad's name, unique id, battery, calibration key and raw axes
  (read with `EVIOCGABS`, which a grab does not stop), so the calibration screen measures what the
  service calibrates. The shell gives a service pad no calibration of its own, and holds and maps
  it for a game as it does any pad; the shell's own virtual pads carry openSU's mark, which the
  service skips, so nothing loops. A service pad that leaves while the service is gone puts its
  physical pad back in the shell's hands.
- Rumble: a game's rumble on the shell's virtual pad goes to the service pad and on to the
  physical one; the shell scales it to Vibration strength once and the service plays it as it
  comes.
- A service that starts after the shell (a restart after a crash): it writes its pid into the lock
  file once it holds the lock; the shell watches the runtime directory, and on that write lets go
  of the pads the service serves. The service tries again once a second for a pad another reader
  holds, so it takes each pad once the shell has let go.
- Without the service (another distro, or the unit stopped) no lock is held and openSU reads the
  physical pads as before.
- opensu-os gives the session's user the Config device with a udev rule, as logind does for pads:
  `SUBSYSTEM=="input", KERNEL=="event*", ATTRS{name}=="ASUS ROG Ally Config", TAG+="uaccess"`.

## Acceptance

- A game started from openSU on the Ally lists exactly one pad per physical controller in SDL's
  pad list, with and without the service.
- The Ally's left button opens openSU's Guide menu, its right button the Quick menu, in openSU and
  in a game; a program outside openSU sees Guide.
- A calibrated stick rests at centre in a program outside openSU and in openSU's games, without
  being calibrated twice.

## Progress

- Built: the service, the shell's service-pad reading, the companion keys, the id choice, the
  unit (`tests/gamepad/pads_test` `theServiceServesEveryProgram`, `handheld_buttons_test`).
- To prove: Fedora with uinput stand-ins for the Ally's devices, then the Ally once opensu-os
  installs the unit and the udev rule.

## Open

- A program started outside openSU still lists each physical pad beside its service pad: a grab
  hides a pad's events, not its node, and SDL lists a grabbed node. Games openSU starts keep only
  the shell's id and are unaffected. Hiding the physical nodes needs the service to read them while
  the session's user cannot: a system service with its own access and udev rules that leave the
  physical pads out of `uaccess`, which is opensu-os's to decide.

- Vibration strength reaches a program outside openSU only while openSU runs and holds the pads.
- The Ally's M1 and M2 arrive on the N-KEY keyboard device, which the service does not read.
- The second press of the same Ally button may not reach evdev (issue 314); if seen, the fix is
  the driver reporting each press's release.
