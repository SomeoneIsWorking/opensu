---
id: 243
title: PyroWave can be turned off
status: in-progress
created: 2026-12-07
---

# PyroWave can be turned off

The player, 2026-12-07 (Fedora desktop):

- "[quote removed]"
- "[quote removed]"Steam switched to PyroWave for much faster streaming" etc and people
  were saying it's much faster, I thought it was gonna be more efficient not the opposite"
- "[quote removed]"
(after hearing that PyroWave trades bandwidth
  for latency and is used only on a link that carries it)

## Design

- The switch is the build's: `tools.check --pyrowave off` builds neither PyroWave nor Granite (no
  third-party prefix for them) and configures `PAINTEDWALL_BUILD_PYROWAVE=OFF`; that Painted Wall
  neither offers nor asks for PyroWave, as a host or a guest, and remote play codes video with the
  hardware codecs alone. On by default, so packages keep it.
- Turned off on the player's Fedora desktop; the ROG Ally keeps it.

## State

- Built: the Fedora desktop's `build/check` tree and its `~/.local` install are built with
  `--pyrowave off` (the binary links no `libpyrowave-shared`; the stale library and the Linux
  PyroWave prefixes are removed); the stream tests pass there, the PyroWave-only checks skipped.
  Not yet shown in a remote play session from this machine.
