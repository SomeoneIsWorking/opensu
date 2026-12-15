---
id: 307
title: Docked, the picture goes to the TV but the sound to the handheld's speakers
status: open
symptom: the Ally docked to the TV, a remote game's picture went to the TV (off, so blank) while its sound came from the Ally's own speakers
state_items: []
tags: [audio, display, dock]
created: 2026-12-15
updated: 2026-12-15
---

# Docked, the picture goes to the TV but the sound to the handheld's speakers

Seen 2026-12-15 by the user on the ROG Ally (opensu-os), docked to the TV with the TV off, during
the agent's Baba Is You remote-play proof: the sound played on the Ally's speakers while the picture
was sent to the TV.

The user's view: sound and picture should at least go to the same place by default, but must not be
tied together, because a screen may have no speakers. A screen cannot be trusted to say whether it
has: a monitor reports an audio output (its headphone jack) whether or not speakers are plugged in.

Expected: by default the sound follows the screen openSU shows on (the output's HDMI/DP sink when it
has one); the player can pick another output (plan 92's Devices › Audio) and that choice is kept
per screen, so a monitor without speakers is set once and stays set.

## Who chose the speakers (2026-12-15, read on the Ally, TV still off)

WirePlumber, not openSU. openSU's sound plays on SDL's default device, which follows PipeWire's
default sink. WirePlumber's configured default is the TV's DP sink
(`default.configured.audio.sink=alsa_output.pci-0000_09_00.1.hdmi-stereo`), but with the TV off
its jack reports no audio (`output:hdmi-stereo ... available: no`), so WirePlumber set the Radeon
HDMI card's profile to `off`: there was no TV sink at all, and the default fell to the next one
it remembers, the Ally's analog speakers. Bazzite's ROG Ally filter-chain sink was not involved (it
is in the remembered list but not present). The picture stayed on DP-2, which KWin keeps enabled
while the TV is in standby (`dpms mode for screen DP-2: off`).

So "the TV's sink" does not exist while the TV is off; following the screen needs openSU to name
the sink of the output it shows on when that output has one, and to say plainly when it has none
rather than letting the default fall to another device.
