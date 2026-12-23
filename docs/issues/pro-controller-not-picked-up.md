---
id: 348
title: A Pro Controller connected to the Ally is not picked up as a controller
status: investigating
symptom: a Pro Controller paired over Bluetooth on the Ally connects at the Bluetooth level but never shows up as a controller in openSU
state_items: S003
tags: [input, bluetooth]
created: 2026-12-18
updated: 2026-12-23
---

# A Pro Controller connected to the Ally is not picked up as a controller

Reported 2026-12-18 (ROG Ally): a Pro Controller connected on the Ally is not picked up as a
controller in openSU.

Expected: the controller shows in Devices › Controllers and drives the shell and games.

## Findings (2026-12-18, Ally)

- BlueZ 5.88 goes through the connect at the Bluetooth level (`Connected: yes`, ACL up) but
  rejects the HID profile: `profiles/input/device.c:hidp_add_connection() Rejected connection
  from !bonded device /org/bluez/hci0/dev_98_B6_E9_FF_12_8C`.
- No HID device is created and the kernel makes no input node for the controller: only the Ally
  pad and `openSU pad` nodes exist in `/dev/input`. openSU scans evdev nodes, so there is nothing
  for it to read, and its log never names the controller.
- `/var/lib/bluetooth/CC:5E:F8:5E:2E:8E/98:B6:E9:FF:12:8C/info` has `Trusted=true` and no
  `[LinkKey]`; `Bonded` is false and after the link drops `Paired` is false too, so the pairing
  never stored a bond.

## Findings (2026-12-18 later, Ally, reported again as not working)

- The bond is stored now: `bluetoothctl info` shows Paired, Bonded and Trusted yes.
- The controller connected at 14:40 and 14:43 local time. The HID device came up (hid-generic made
  an input node for a moment, and openSU logged a nameless controller connecting and going), then
  hid-nintendo took it and its probe timed out: `Failed to get joycon info; ret=-110`, `Failed to
  initialize controller`, `probe with driver nintendo failed with error -110`. The controller did
  not answer the driver's first subcommand over Bluetooth, so no input node is left.
- Nothing else had the device open: no Steam, joycond, InputPlumber or HHD runs, and openSU opens
  hidraw only for Wii remotes (057e:0306, 0330) and DolphinBars, never 057e:2009.
- The Ally's Bluetooth is the MediaTek MT7922; `bluetooth.disable_ertm` is Y. The kernel is
  openSU OS's 7.3.8, whose hid-nintendo carries no patch.

- Reported 2026-12-18 again, Bluetooth connected: the 14:51 connect failed the same way, and a
  rebind to `nintendo` through sysfs times out the same way on demand. A btmon capture of that
  rebind shows the host sending the first subcommand (request device info, `a2 01 … 02`) twice,
  each completed at the HCI level, and no packet at all coming back from the controller in 8 s.
  The output path reaches the radio; the controller answers nothing. hid-generic refuses the
  device while hid-nintendo claims its id, so no node is left for openSU.
- Reports of this probe timeout elsewhere are mostly clone controllers that use 057e:2009 but do
  not answer Nintendo's subcommands; none tie it to the MT7922. The address's 98:B6:E9 prefix is
  Nintendo's. Pairing the same controller on Fedora would tell the controller apart from the
  Ally's radio.

- Paired with Fedora the same day (its own radio, Fedora's kernel): bonded and connected, and
  hid-nintendo's probe timed out the same way (`Failed to get joycon info; ret=-110`). The fault
  is the controller's, not the Ally's radio: it does not answer Nintendo's subcommands, as clones
  that borrow 057e:2009 do. hid-generic made an input node for a moment before hid-nintendo took
  the device, so the controller does send plain HID reports.

- The controller is a Monster Pusat Clutch Gamepad, an off-brand pad that has always worked on a
  real Switch (the player, 2026-12-18). So it speaks the Switch's protocol to a Switch but does not
  answer hid-nintendo's first subcommand from Linux. Both hosts run
  BlueZ 5.88 with `UserspaceHID` at its default, true since 2024: the HID link is bluetoothd's
  uhid device, not the kernel's hidp. Others found controllers that broke under it worked again
  with `UserspaceHID=false` (BlueZ issue 771, a DualShock 3), and a Switch Pro pad run through
  hid-nintendo with it false (pollen-robotics/microduck_yocto PR 136).

- Tested on the Ally 2026-12-18 with `UserspaceHID=false` (the original kept as
  `/etc/bluetooth/input.conf.orig`): the pad pairs and connects but stores no link key (Paired
  yes, Bonded no), and bluetoothd refuses its HID link: `Rejected connection from !bonded device`
  (`ClassicBondedOnly`, true by default). Whether hid-nintendo's probe passes on the kernel's hidp
  is still untested; it needs `ClassicBondedOnly=false` for a reconnect, a lowered security check
  the player has to allow.

- With `ClassicBondedOnly=false` too, the restart dropped the pad and the Ally cannot open the
  link itself (`Host is down`); the pad did not reconnect in a two-minute watch, so the kernel
  path stays untested. The Ally's `input.conf` is back to its shipped defaults.

- Run again with the player pairing while watched (15:49): on the kernel's hidp, the pad
  connected and hid-nintendo's probe timed out exactly as through uhid. BlueZ's userspace HID is
  not the cause; the pad does not answer hid-nintendo's request for device info on any path. The
  Ally's `input.conf` was put back to its shipped defaults after the run.

- The pad used to work on Fedora, a long while ago (the player, 2026-12-18); no log here goes back
  to it. hid-nintendo's probe has changed since: in 6.6 `joycon_init` began with the stick and IMU
  calibration reads (SPI, failures only warned) and asked for device info later in probe; in 7.3
  `joycon_init` asks for device info first ("needed to retrieve the controller type"), 2 s and
  one retry, and fails the probe without it. A pad that ignores subcommand 0x02, or answers only
  after other requests, worked then and fails now. Every subcommand during init also carries
  all-zero rumble bytes, where a Switch sends neutral rumble; that is the same in 6.6, but some
  third-party pads drop packets with invalid rumble.

- Probed by hand on the Ally (16:05, `scratch/348/probe_pad.py`, hid_nintendo kept off so
  hid-generic gave a hidraw node; paired through an agent, so it bonded). Freshly connected, the
  pad sends no input reports at all. The first subcommand (device info, a 49-byte report) got no
  answer; from the second on it answered every one, device info, SPI read and report mode, with
  zero or neutral rumble alike, and streamed 0x30 reports at about 40 Hz. Rumble bytes do not
  matter. Loading hid_nintendo then re-probed the awake pad and it came up whole (sticks, IMU,
  player LED), and openSU read it: `controller ready: Pro Controller`.
- So the pad ignores the first request after connecting. hid-nintendo sends its device-info
  request at most twice, 2 s apart, as 11-byte reports, and gets no answer to either; the hand
  probe's second request, 1.5 s after the first and 49 bytes long, was answered.

- On a reconnect the pad answers nothing (16:07, `scratch/348/probe_len.py`): five 11-byte and three
  49-byte device-info requests, 2 s apart, got no reply and no input report at all. Length and
  the first-request idea are both ruled out; what differs is the connection. The answering run was
  a fresh pairing with the host opening the link; the silent one was the pad reconnecting itself.
  The pad takes no host-opened connection outside pairing mode (`br-connection-create-socket`).

- The rule (16:20 to 16:26, btmon capture and `scratch/348/probe_rumble.py`): after any connection,
  fresh pairing or reconnect, the pad sends six idle 0x3F reports and then answers nothing until
  it gets an output report that is full length (49 bytes) and carries valid rumble data. A
  49-byte report with neutral rumble (`00 01 40 40` per side) was answered in 36 ms on a fresh
  reconnect; short reports and all-zero rumble, alone or together, were never answered first.
  Once woken, it answers hid-nintendo's own 11-byte zero-rumble requests, and hid-nintendo then
  brings it up whole. The earlier notes that rumble bytes and length do not matter were wrong:
  each run varied one of the two.
- The second fault, in openSU: at 16:25 hid-nintendo made the pad's input node, but openSU never
  showed it. opensu-pads still held the 16:05 pad: a pad lent to the shell is left out of the
  service's poll (`src/gamepad/evdev_pads.cpp:EvdevPads::run`), so the service never sees its node
  go and never drops it, and `EvdevPads::add` then skips a new pad on the same node path
  (`/dev/input/event20`). On the Ally the service held three removed nodes.

- Proved on the Ally (17:42): hid-nintendo built from the kernel fork with the change below,
  loaded in place of the shipped module, brought the Clutch up on a reconnect from Home at the
  first try (sticks, IMU, player LED), and openSU read it through opensu-pads (`controller ready:
  Pro Controller`). The change: rumble and subcommand output reports are padded to the full 49
  bytes, and the rumble queue starts at the Switch's neutral data (`00 01 40 40` per side) rather
  than zeros.

- Fedora runs Fedora's stock kernel, whose hid-nintendo (7.3.8 and 7.3.9) is byte-identical to the
  fork's, so it fails the same way. The patched module is built for both kernels
  (`scratch/348/fedora/<kernel>/hid-nintendo.ko`) and installs into `/lib/modules/<kernel>/updates`
  with the player's sudo; a later Fedora kernel goes back to the stock driver until the fix is
  upstream.

## Next

The driver change goes onto the kernel fork's `opensu-7.3.8-ogc4` branch and into opensu-os's
kernel pin, with opensu-os's `vendor/opensu` moved to the opensu-pads fix (e68cf839b), in one
image. The module loaded by hand lasts until the Ally reboots.

Upstream only once the patch is shown minimal and safe (the player, 2026-12-18). Reviewed so far:
the neutral bytes equal what `joycon_encode_rumble` gives for 160/320 Hz at amplitude 0, so they
agree with the driver's own idle rumble. Not yet shown: that both halves are needed. The one
11-byte neutral request tested came after two zero-rumble ones, and the one 49-byte zero-rumble
request first on a connection came after 11-byte ones, so each half rests on a single confounded
run. Before sending: on fresh connections, first request 11-byte neutral alone, then 49-byte zero
alone, a few times each; drop a half that is not needed; and run the patched driver with any other
Switch-protocol pad at hand (an official Pro Controller or Joy-Con, an 8BitDo) to show no
regression, since the padding changes every rumble report for every pad.

Regression check, 2026-12-18 on the Ally, with knockoff Joy-Cons (L 88:10:67:67:5F:F9, R
86:10:67:67:72:5F), each reconnected fresh under the stock and the patched module: the same probe
log line for line (cals, IMU, player LED; the right one's home LED request goes unanswered under
both), and a strong 1.5 s rumble played through the patched driver was felt by the player. Not
covered: an official Pro Controller or Joy-Con.

Both halves are needed (17:51 to 17:54, `scratch/348/isolate.sh`, each run a fresh reconnect from
Home with hid-nintendo kept off): 11-byte requests with neutral rumble, three per run, two runs,
none answered; 49-byte requests with zero rumble, the same, none answered; the control, 49 bytes
with neutral rumble, was answered at the first request (36 ms).

Upstream draft (2026-12-18): the patch on the HID tree's `for-next` (05d8c8475), as
`git format-patch` output to linux-input with the driver's and HID's maintainers in Cc; it builds
apart from APIs newer than the 7.3.9 headers it was checked against. Not sent: the player reviews it
first, and it goes out through `b4`'s kernel.org endpoint, since Gmail's web editor breaks a patch's
tabs.

Held back 2026-12-18: the player is reluctant to send the patch upstream, so it is not sent. The fix
lives in openSU OS's kernel fork only; the draft stays in `scratch/348/upstream` until the player
decides otherwise.

2026-12-23: the Ally's own image carries the driver fix (kernel 7.3.8-ogc4.1.opensu5, booted since 19 December), so
the module loaded by hand is no longer needed. Left, for the player: press Home on the Clutch with openSU open on the
Ally, and see it under Devices › Controllers. This PC still runs Fedora's stock driver, without the fix.
