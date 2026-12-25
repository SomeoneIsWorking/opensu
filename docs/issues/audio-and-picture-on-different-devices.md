---
id: 307
title: Docked, the picture goes to the TV but the sound to the handheld's speakers
status: resolved
symptom: the Ally docked to the TV, a remote game's picture went to the TV (off, so blank) while its sound came from the Ally's own speakers
state_items: []
tags: [audio, display, dock]
created: 2026-12-15
updated: 2026-12-16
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

## Design (2026-12-15, not built)

- **Which sink a screen has.** The output openSU shows on is a DRM connector (`DP-2`). Its GPU's
  PCI device has an HD-audio function beside it (`0000:09:00.0` the GPU, `.1` its audio), which is
  PipeWire's `alsa_card.pci-0000_09_00.1`; of that card's HDMI/DP ports, the one whose ELD names the
  same monitor as the connector's EDID (`/proc/asound/cardN/eld#*`, `monitor_name`) is the screen's.
  A screen without such a port, or whose port reports no audio now (the TV off, as here), has no
  sink at this moment. Owner: a new `audio::ScreenSink` lookup beside `audio::VolumeBackend`, pure
  over the sysfs, procfs and `wpctl`/`pactl` text it is given, so it is tested on captured files.
- **What follows it.** openSU's own sound (`SdlSoundPlayer`, the remote guest's `LiveSound`) opens
  the screen's sink by name instead of the system default, and a game openSU launches gets it as
  `PIPEWIRE_NODE`/`PULSE_SINK`, as remote play's sink is given now. The system default is not
  changed, so the desktop's own choice stays its own.
- **When the screen has no sink now** the system default plays, and Devices › Audio says so
  ("<screen> has no sound now; playing on <sink>"). When it gains one (the TV turned on), openSU's
  streams move to it.
- **The player's choice, per screen.** Devices › Audio (plan 92) offers "Follow the screen" (the
  default) or a sink, kept per screen under its EDID identity (make, model, serial), so a monitor
  that reports audio without speakers is set once to another output and stays set.

## Read on the Ally, docked, TV off (2026-12-16, new opensu-os image)

- DRM: `card1-DP-2` connected and enabled, DPMS On; `eDP-1` connected, disabled. DP-2's EDID reads
  (256 bytes) with the TV off: monitor name descriptor `58UHD_LCD_TV`, maker `VES`, product
  `0x3700`.
- ALSA: `card0/eld#0.0` `monitor_present 1`, `eld_valid 1`, `monitor_name 58UHD_LCD_TV`,
  DisplayPort.
- PipeWire (`pactl -f json list cards`): `alsa_card.pci-0000_09_00.1` (the GPU `0000:09:00.0`'s
  audio function) on `output:hdmi-stereo`, port `hdmi-output-0` available, its
  `device.product.name` `58UHD_LCD_TV`; sink `alsa_output.pci-0000_09_00.1.hdmi-stereo` with that
  active port, and it is the default.

So in standby this TV keeps its ELD and the sink exists: sound and picture both go to the TV.
2026-12-15's case (port unavailable, card profile `off`, default on the speakers) is the TV fully
off or its ELD dropped; both states have to be handled.

Matching, from this data: the screen openSU shows on is a connector; its EDID's monitor name equals
the HDMI/DP port's `device.product.name` on the audio function of the connector's own GPU (the
same PCI device, function 1); the screen's sink is the sink whose `active_port` is that port.
Maker and product from the EDID break a tie between two screens of the same name. When no port
names the screen, or the port is not available (no sink for it), the screen has no sound now:
openSU plays on the system default and Devices › Audio says so; when the port turns available and
its sink appears, openSU's own streams move to it.


## Built: sound follows the screen (2026-12-16)

`display::shownScreen` names the screen openSU shows on (enabled, an external one before a
built-in one, an enabled one first: a blanked screen reads disabled) with its EDID name and GPU;
`audio::screenSinkOf` finds its sink as above;
`app::ScreenSound` reads both every 10 s off the loop and logs each change (`sound follows the
screen DP-2 (58UHD_LCD_TV) to alsa_output...`, or that the screen has no sound now and the system
default plays). openSU's own sound (`SdlSoundPlayer::follow`, so remote play's live sound too) opens
that sink's device, moving when nothing but the UI sounds holds it, and a game the player starts
gets `PIPEWIRE_NODE`/`PULSE_SINK` naming it. The system default is left alone.

Shown on the Ally, undocked with its panel blanked (2026-12-16, 7d0946bb): eDP-1 reads `connected
disabled`, and openSU logs `the screen eDP-1 (TL070FVXS01-0) has no sound output; sound plays on
the system default` (`ally-speakers`). Before the fix it logged that no screen was shown. The TV
case waits for the TV to be on.

## Built: the player's choice per screen (2026-12-16)

Devices › Audio, while a screen is shown, heads with that screen and what plays (`plays on its own
sound, <sink>`, `has no sound now; the system default plays`, `plays on <sink>`), then Follow the
screen (on by default) and every sink. Picking a sink keeps it for that screen in settings'
`screenSinks` under the screen's EDID identity (`VES:3700:16843009`: maker, product code, serial).
While that sink is missing, the screen's own plays, and the choice stays. Follow the screen forgets
it. With no screen known (off Linux, no DRM), the tab is the default output list as before.
`screen_sound_test` drives it over a fake screen and `pactl` text. Shown on the Ally, undocked, in
a hidden run (2026-12-16): the tab read `TL070FVXS01-0 (eDP-1) has no sound output; the system
default plays` with Follow the screen On. Picking ROG Ally logged `plays on its chosen
ally-speakers` and the tab showed it In use. Follow the screen put the first line back. The TV
case waits for the TV to be on.

## The TV case, on the docked Ally

openSU's log there has `sound follows the screen DP-2 (58UHD_LCD_TV) to alsa_output.pci-0000_09_00.1.hdmi-stereo` 92 times
from 2026-12-16 to 2026-12-25, within seconds of each start and each time the screen comes on. With the screen off the TV has no
sound output, and the system default plays.
