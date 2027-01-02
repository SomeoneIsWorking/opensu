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

Still silent at 15:51 with this fix installed, openSU's own sounds too: the game's sound reached the HDMI sink (RMS 0.03), the ALSA device ran, the TV's ELD
was valid and no switch was off. So a second fault lies between the graphics chip and the TV. At 15:52 the card's profile was put off and on and the
screen turned off and on (`/screen/off`, `/screen/on`); whether that brought the sound back is not known yet.
