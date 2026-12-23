---
id: 298
title: Xbox dongle present but dead after a long sleep
status: investigating
symptom: after the PC sleeps for about an hour and wakes, the dongle is still listed but controllers do not work until it is unplugged and replugged
state_items: []
tags: [input, xone, sleep]
created: 2026-12-15
updated: 2026-12-23
---

# Xbox dongle present but dead after a long sleep

Reported 2026-12-15 (Fedora PC, xone fork): sometimes, after the PC sleeps for an hour or so and
wakes, the dongle looks present but nothing works until it is replugged. The user suggests
reproducing it by simulating that state (dongle enumerated, radio not working), e.g. a
suspend/resume or USB autosuspend cycle. Possibly related to the driver fork's
`dongle-led-no-blink-on-pairing` issue (no blink after an autosuspend/resume).

Owner: the driver fork's suspend/resume path. openSU should also show the dongle as not working
rather than present (plan [297](../plans/xbox-dongle.md)).

Causes, from the PC's journal (2026-12-15). The player's case was after system sleep, and they could not make
it happen reliably. The journal shows two ways the dongle went dead:

- Idle autosuspend (boot -4): the dongle's radio suspended at 20:09, and the next dongle event is the replug at 21:17,
  with no resume before it. The fork, then based on medusalix/xone, suspended the radio 60 s after the last
  controller left and relied on wake-on-wireless to resume it. The maintained xone (dlundqvist/xone) turns the
  dongle's autosuspend off (b165dbc, 295a992). On the PC (2026-12-15) the dongle's `power/control` is `on` and its
  `runtime_status` `active`, so this path no longer runs: avoided by design, not by a resume that now works.
- System sleep (boot -2 to -1): PM suspend began on 2026-12-12 at 01:56:52, and the next dongle event is a replug at
  11:38. The maintained driver's `reset_resume` path (#184), with its traffic routing restored after wake-on-wireless
  (#185) and #244, is the fix named for this case. It is not proven yet: the player will sleep and wake the PC over
  the coming days and report.

The fork now sits on the maintained xone (`master` of SomeoneIsWorking/xone, fdba5e5). The player installed it on
2026-12-15 (`setup.sh install`, 0.5.8-45-gdc21c34); after a replug the controller connects and turns off through
`power_off` without root. An uncommitted 2026-12-10 change that reset the device on a failed resume was dropped,
no resume having failed. The install first left the dongle unbound (the fork's
`docs/issues/dongle-left-unbound-on-install.md`, fixed in its `setup.sh`). Still open: the sleep case above, and
pairing from the shortcut.

openSU's side (2026-12-15): Devices › Controllers shows a suspended dongle as Not working and says to
replug it (plan 297).

Seen again 2026-12-16 (Fedora PC, fork 0.5.8-45-gdc21c34). The player confirmed this is the breakage
they meant. The adapter (045e:02e6, the driver flags its MAC as a likely clone) worked from 2026-12-15
21:08 until the system sleep at 2026-12-16 09:11:31. Since resume it has not come back as a USB device
at all: port 3-2 logs `device descriptor read/64, error -110` and `device not accepting address,
error -62` over two thousand times, still retrying at 16:10. So the reset_resume fix above did not
help this case. The adapter's own firmware stops answering USB enumeration, below anything the
driver's resume path sees, and only a replug (power cycle of the port) brings it back.

Traced 2026-12-16 (the fork's `docs/issues/dongle-gone-after-system-sleep.md`). On every system sleep
`transport/dongle.c:xone_dongle_suspend` stopped the MAC and armed wake-on-wireless
(`transport/mt76.c:xone_mt76_suspend_radio`), and `xone_dongle_fw_load` forced the adapter's USB
remote wakeup on. The adapter keeps power in S3, so Microsoft's firmware spent the hours suspended
and ready to signal a wake that this PC cannot take, because bus 3's root hub has wakeup disabled.
On resume the host reset the port and the firmware never answered. That the firmware hangs on an
unanswered wake is inferred: its code is closed, and only one failure is logged. Cutting power
from software is not possible: the xHCI's hcc params (`0x0278ffe5`) have no port power control, so
writing a port's `disable` would leave VBUS on.

Fix in the fork (5e63462, not installed yet): wake-on-wireless is armed only when the USB core arms
remote wakeup for that sleep (`udev->do_remote_wakeup`), and the driver no longer forces the
adapter's wakeup on. By default the radio is just stopped, and the journal says so
(`xone_mt76_suspend_radio: radio stopped, wake-on-wireless off`). Left to prove: install it, then
the adapter enumerating and a controller connecting after an S3 sleep of several hours.

openSU's side: while xone is loaded but has no adapter, Devices › Controllers lists each USB port
holding a device that never finished connecting (port state `default` or `addressed`). The row
reads "Xbox wireless adapter", Not responding, and asks the player to replug it if that port is
the adapter (`device::findXboxDongles`, `DongleHealth::NotResponding`).
Shown on Fedora the same day with the adapter hung on port 3-2 (plan xbox-dongle).


Also from the player, 2026-12-16 (Fedora PC): with a controller connected the adapter's light is on as
expected, but after the PC was turned off or put to sleep (they do not remember which) the light
stayed the same rather than following the PC. To check during the overnight test: whether the light
is on or off while the PC sleeps with the new driver (radio stopped, wake-on-wireless off).

The player, 2026-12-16: the PC's firmware is set to keep USB powered while the PC is off or
asleep, turned on earlier in the hope that the adapter would stop dying. It did not help. That
setting is what keeps the adapter's firmware alive (and its light on) across sleep, and so lets it
hang. Turning it off would cut the adapter's power at each sleep, the same as a replug, at the
cost of USB keyboards and mice no longer waking the PC. Kept as the fallback if the driver fix fails.

2026-12-16 19:44, test setup: the fork 0.5.8-51-g5e63462 (wake-on-wireless armed only when USB remote
wakeup is) is installed. A hand-made `/etc/udev/rules.d/99-xone-wakeup.rules` from 2026-04-22 forced
the adapter's (and AMD USB devices') `power/wakeup` to enabled, which would have armed it anyway. The
player removed it and replugged; the adapter now reads `wakeup=disabled`. Controller wake of the PC
is given up for this test. Next: long sleeps, checked for `radio stopped, wake-on-wireless off` and
no failed enumeration on port 3-2 after resume.

2026-12-16, after the 19:44 replug: the adapter enumerated (device 11) and disconnected in the same
second. Since then the kernel's `usb_hub_wq` worker (PID 660094) has spun at about 80% of a core.
Port 3-2 still shows the device bound to the generic `usb` driver, with no interface. Reading its
`product` attribute blocks, which is what hung psxport's SDL gamepad scan (libusb). There is no
kernel message after the disconnect. The stack needs root (`sudo cat /proc/660094/stack`, a few
times). Unknown so far: is it xone's disconnect (the fork 5e63462) or the USB core looping? The
long-sleep test is void until the port is free. Clear it by unplugging the adapter, or by a reboot
if that hangs.

Profile of the spinning worker (perf, 5 s): 71% in `usb_kill_anchored_urbs` called from
`xone_dongle_destroy` ← `xone_dongle_disconnect` ← `usb_disconnect` ← `hub_event`. xone's
disconnect never ends because its URB anchor never empties: something re-anchors an URB while the
kill loop runs. The owner is xone's dongle teardown. The loop holds the hub worker, so an unplug
cannot clear it; only a reboot does.

Cause of the spin, fixed in the xone fork 0703307 (its issue 5). `xone_dongle_init_urbs_in` put each IN
URB on `urbs_in_busy` before submitting it. When the submit failed (the adapter had already left the
bus during firmware load), the URB stayed anchored but was never submitted. The USB core removes a
URB from its anchor only at giveback, so `usb_kill_anchored_urbs` in `xone_dongle_destroy` looped
forever. The resume path had the same pattern. A single helper now anchors and submits, and on
failure moves the URB back to idle. Shown in a QEMU guest on this PC's 7.3.8 kernel with a
`dummy_hcd` gadget posing as the adapter: HEAD hangs with the field stack, while the fix disconnects
at once. Upstream xone master has the same bug, and its open PR #241 fixes it the same way.
Install: reboot first (the stuck worker holds the module), then `sudo ./setup.sh install` in the
xone checkout. The long-sleep test resumes on that driver.

2026-12-16 20:43: the reboot hung on shutdown, as the VM had shown (shutdown waits on the stuck
device's lock). Unplugging the adapter let it finish. The fork 0703307 (0.5.8-52-g0703307) is
installed. Next: plug the adapter in, confirm a clean bind, then run the long-sleep test.

2026-12-16 20:50: after a reinstall, 0.5.8-52-g0703307 is loaded. The adapter, replugged into another
port, enumerated as 1-1 (bus 1, no longer 3-2) and bound to xone-dongle with no errors, with
`wakeup=disabled` and runtime power `on`. The long-sleep test runs on this setup; check the 1-1
port, not 3-2.

2026-12-23: the PC has not slept since that reinstall (up since 16 December, no suspend in the kernel's log). The
adapter is still bound on port 1-1 with 0.5.8-52-g0703307 and `wakeup=disabled`. Left, for the player: let the PC
sleep an hour or more with the adapter plugged in, then see that a controller works after it wakes.
