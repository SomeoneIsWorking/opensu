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

## Design

- `opensu-pads` (`src/pad_service/`) is the service: a systemd user unit,
  `packaging/systemd/opensu-pads.service`, which opensu-os installs as
  `/usr/lib/systemd/user/opensu-pads.service`, wanted by `default.target`, restarted on failure.
  It is built by the shell's tree and by `OPENSU_PRODUCT=os`, which builds opensu-os's programs
  alone (`opensu-input-method` and `opensu-pads`, formerly the `input-method` product).
- It is `gamepad::EvdevPads` in its service role: every gamepad but a Wii Remote's parts and
  openSU's own pads is grabbed and given a live virtual pad with no mapping, as a held game's pads
  are. The service's translator forwards Guide and the back buttons and has no Start and Select
  stand-in or chords; those stay the shell's. A service pad is an Xbox One S pad (045e:02ea), or a
  DualShock 4 for a pad with motion sensors, named "openSU pad", with the phys
  `opensu/pads/<node>` naming the physical node it stands for. Its id is not the shell's virtual
  pads' 045e:028e, so a game openSU holds, told to see only those, never sees it.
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
- Without the service (another distro, or the unit stopped) no lock is held and openSU reads the
  physical pads as before.

## Open

- Vibration strength reaches a program outside openSU only while openSU runs and holds the pads.
- The Ally's M1 and M2 arrive on the N-KEY keyboard device, which the service does not read.
- The second press of the same Ally button may not reach evdev (issue 314); if seen, the fix is
  the driver reporting each press's release.
