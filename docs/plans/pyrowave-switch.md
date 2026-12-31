---
id: 243
title: PyroWave can be turned off
status: done
created: 2026-12-07
---

# PyroWave can be turned off

The player, 2026-12-07 (Fedora desktop):

- PyroWave suits only very high bandwidth, so it is not wanted.
- News of Steam moving to PyroWave for faster streaming suggested it was more efficient, not the
  opposite.
- It should be possible to turn it off, and off on this machine; removal had been asked since it
  will not be used and brings many dependencies (after hearing that PyroWave trades bandwidth
  for latency and is used only on a link that carries it)

## Design

- The switch is the build's: `tools.check --pyrowave off` builds neither PyroWave nor Granite (no
  third-party prefix for them) and configures `OPENSU_BUILD_PYROWAVE=OFF`; that openSU
  neither offers nor asks for PyroWave, as a host or a guest, and remote play codes video with the
  hardware codecs alone. On by default, so packages keep it.
- Turned off on the player's Fedora desktop and, since the player said again on 2026-12-31 that PyroWave is not wanted, on the ROG Ally.

## State

- Built: the Fedora desktop's `build/check` tree and its `~/.local` install are built with
  `--pyrowave off` (the binary links no `libpyrowave-shared`; the stale library and the Linux
  PyroWave prefixes are removed); the stream tests pass there, the PyroWave-only checks skipped.
  Not yet shown in a remote play session from this machine.
- Shown 2026-12-25 between two hidden openSUs: the desktop's installed build (PyroWave off) hosted a guest built with
  PyroWave, and the stream was coded in HEVC on the graphics card, 60 pictures a second with none dropped. Done.
