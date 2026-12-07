# PyroWave can be turned off

The player, 2026-12-07 (Fedora desktop):

- "Hell man, I was stupid, PyroWave is only for VERY high bandwidth, I don't want it"
- "I read news where it said "Steam switched to PyroWave for much faster streaming" etc and people
  were saying it's much faster, I thought it was gonna be more efficient not the opposite"
- "Just allow me to disable it and set it disabled here, I asked for removal since I won't be using
  it and it brings a ton of additional dependencies" (after hearing that PyroWave trades bandwidth
  for latency and is used only on a link that carries it)

## Design

- A PyroWave switch in Settings: off, this Painted Wall neither offers nor asks for PyroWave, as a
  host or a guest, and remote play uses the hardware codecs only. On by default.
- Turned off on the player's Fedora desktop.

## State

- Not built.
