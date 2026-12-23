---
id: 92
title: Audio devices, per-game audio, and one volume display
status: done
created: 2026-11-25
updated: 2026-12-23
---

# Audio devices, per-game audio, and one volume display

Requested 2026-11-25 from the Ally: showing the audio devices, choosing output and input, configuring each, and perhaps per-game audio, in desktop mode (not session mode), when the desktop has its own volume display, ours does not show, and
options such as Audio should not be shown only to say they are in the Guide; duplicate them there.

## What it does

1. **Every Guide-only setting also in Settings or Devices.** Rows that say "In the Guide menu"
   (Devices › Display's brightness and interface size, the volume) become the same controls the
   Guide has, each built by one owner that both use (as `interface_size_setting` does).
2. **Devices › Audio** lists outputs and inputs (PipeWire sinks and sources through
   `audio::VolumeBackend`): pick the default of each, and each one's own volume and mute. While a
   screen is shown, picking an output sets where openSU and the games it starts play on that screen,
   kept per screen, and leaves the system default alone (issue 307,
   `docs/issues/audio-and-picture-on-different-devices.md`); the system default is picked only
   where no screen is known.
3. **Per-game audio**: a game setting for its output device (and volume), applied to the game's
   streams when it starts.
4. **One volume display**: outside openSU's own session, where the desktop shows its own volume
   display (KDE Plasma's plasma-pa), openSU's overlay stays hidden; in session mode it is the only
   one.

## Found on the Ally (Bazzite), not openSU's

Bazzite's ROG Ally DSP is a PipeWire filter chain: a virtual sink "ROG Ally" feeding "ROG Ally
corrected" into the hardware sink (Ryzen HD Audio Controller Analog Stereo). What is heard is the
filter sink's volume times the hardware sink's, so KDE shows two devices whose levels multiply.
The fix is one of them held at 100% and the other made the default that every volume control
moves.

## Status

In progress. Built: Devices › Audio picks the output for each screen (bf84a9e07), and openSU's volume
display stays hidden on a desktop that draws its own (e187dc437). Not built: per-game audio. What the
Audio page still lacks of element 2, and how far element 1 has come, is not checked here.

## Per-game audio (2026-12-23)

Game settings › Sound: Play through (`sound.output`, applied as the game starts) and Volume
(`sound.volume`, live). Volume is a level beside the stream's own, which the session manager does
not remember, so a game never comes back quiet in the desktop's mixer (`stream::GameStreams`). A
Steam game takes the volume but not the output: the Steam client starts it.

Left: a game's volume changed while it plays, measured on its stream.

## Shown (2026-12-23)

In the same run as [30](../issues/multitasking.md), Volume at 50% while the game played set
its stream to 0.125 on each channel, half on the mixer's cubic scale, and it came back at that after
being behind another game.

## Devices › Audio (2026-12-23)

Elements 1 and 2: the tab is called Audio and has the volume and mute, the output to play through,
the microphone, and a page with the volume of each output and microphone (`app::AudioDevices` over
`audio::SystemVolume`). Devices › Display has the brightness and interface size themselves, no
longer a row that points at the Guide.

## The two tabs seen (2026-12-23)

A hidden run showed Devices › Audio (volume, mute, follow the screen, the outputs, the volume of
each device) and Devices › Display (output, interface size). The machine has no microphone and no
backlight, so those rows were not drawn there; `devices_controller` covers them.
