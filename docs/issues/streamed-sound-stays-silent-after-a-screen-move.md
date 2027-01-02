---
id: 683
title: A streamed game stays silent once its output went and came back
status: open
symptom: during remote play the picture moves between the Ally's screen and the TV and the sound is gone until the stream ends; choosing another output changes nothing
state_items: []
tags: [audio, screens, remote-play, ally]
created: 2027-01-02
updated: 2027-01-02
---

# A streamed game stays silent once its output went and came back

The user, 2027-01-02, Astro Bot from Fedora on the Ally, docked: no sound; "I tried switching to ROG Ally as device, it was still silent".

Measured at 15:39: the game's sink on Fedora had sound (RMS 0.02), the Ally's HDMI sink got zeros from openSU's running stream, and packets arrived with none
lost. The picture had moved between eDP-1 and DP-2 several times in the minute before, and the TV's sink was a new node since.

The Ally's log has "plays on its chosen ally-speakers" at 15:11:20 and 15:38:50 with no "sound plays on" after it: the output picked in Settings was kept and
never opened.

Cause: `SdlSoundPlayer` opened the output by its name, and `follow` left the device alone while a live sound or a loop used it. When that output goes, SDL takes
the sound and plays none of it, and an output that comes back is another one to SDL. So it stayed silent for the rest of the session, and an output chosen in
Settings waited as well.

Fix: the live sounds and loops move with the device (`audio::DeviceStreams`), so `follow` opens the output wanted at once, also when one of the same name came
back, and the default one while there is none.

`sink_return_test` plays a live sound on a PipeWire of its own, destroys its output and makes it anew.

Seen beside it: Settings' "Volume of each device" gave the Ally's speakers and its microphone the same name ("Ryzen HD Audio Controller Analog Stereo" twice).
The microphone is marked now.

Picking ROG Ally was seen to work on the Ally at 15:54 with a game streaming. The volume slider then still showed the system default's 100 % while the
speakers were at 55 %: `SystemVolume::follow` makes it the volume of the output sound plays on (seen at 16:00: 55 on ROG Ally, 100 on the TV).

## Open: the TV itself is silent

At 15:51, with this fix, the TV was silent for openSU's own sounds too. What was measured on the Ally (kernel 7.3.8-ogc4.1.opensu5, DCN 3.1.4):

- The HDMI sink had the game's sound (RMS 0.03), the ALSA device ran, the TV's ELD was valid, no switch was off.
- `DP2_DP_SEC_CNTL` 00101111 and `AFMT2` sample send on: the chip sends sound packets, and the measured M (1000 against N 32768) is there while the device runs.
  The DTN log's `SEC_STREAM_ENABLE` reads 0 all the same and says nothing.
- The dock's converter is a Realtek one (DPCD branch 00:e0:4c, "Dp1.4"). The dock came back at 15:09 and at 15:38:13, each time shortly before the user
  said the sound was gone. So the converter losing the sound on a reconnect is suspected, not shown.

Tried: the card's profile off and on with the screen off and on (15:52); a replug in software (`DP-2/trigger_hotplug`) and the device opened at 44100 and
then 48000 Hz (15:59). Only a listener can tell whether either brought it back.

16:10 to 16:40: the user said the TV's sound "keeps coming and going". The sink had no gap and M was steady (996 to 1000), but the DisplayPort link to the dock had
symbol errors on lane 0 (DPCD 0x210): 4 in a minute, then in 11 of 170 seconds. It ran at HBR3, 2 lanes, for 3840x2160. The user calls the Ally "pretty
roughen up", and replugging the dock and HDMI had not helped. A stronger drive setting was not measured long enough to say.

At 1920x1080 the driver takes HBR2 by itself: no error in 65 s. Set for this TV in openSU (`screenModes`), at the user's wish; the TV offers no 1440p. 4K at 60 over HBR2 also
came up, with an edited EDID (VIC 97 as the preferred mode) and `force_yuv_pixel_format` 1, but it was not measured long enough and nothing of it is kept. Whether the
sound now stays is the user's to say.
