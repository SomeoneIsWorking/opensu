# Emulator handling as swappable recipes

The player, 2026-12-06 (Fedora desktop): non-functional code such as how
to update an emulator could be swappable plugins, Lua scripts or similar.

## Design

- What is specific to one emulator (where its releases are, which file is its build, how its
  version is read, how it is updated, which config it takes for a launch) is a recipe beside
  Painted Wall's code, not compiled into it: data where data says it (`assets/emulators.json`
  already holds the catalog), a Lua plugin (`docs/design/lua-plugins.md`) where it takes logic.
- A recipe can be replaced or added without a Painted Wall release, and a broken one is swapped for a
  fixed one the same way.
- Painted Wall's code keeps the parts every emulator shares: downloading with checks, the kept
  listings, installing beside the version in use, the launch, the pads.

## State

- Not built. The catalog is data; release sources, the update and the config writers (for example
  `library/yuzu_config.cpp`) are C++.
