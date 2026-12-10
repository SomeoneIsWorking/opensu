---
id: 241
title: Emulator handling as swappable recipes
status: planned
created: 2026-12-06
---

# Emulator handling as swappable recipes

The player, 2026-12-06 (Fedora desktop): recipes that are not product code, such as how to update an
emulator, could be swappable plugins, Lua scripts or the like.
- Libretro cores can also come from outside, such as the player's own mGBA fork for netplay (the
  same day).
- A core's source shipping inside openSU is not good; the player meant their own mGBA libretro fork
  for netplay (the same day).

## Design

- What is specific to one emulator (where its releases are, which file is its build, how its
  version is read, how it is updated, which config it takes for a launch) is a recipe beside
  openSU's code, not compiled into it: data where data says it (`assets/emulators.json`
  already holds the catalog), a Lua plugin (`docs/design/lua-plugins.md`) where it takes logic.
- The built-in cores too: each libretro core's source is a recipe, the libretro buildbot or another
  project's releases, such as the player's own mGBA fork with netplay
  (`SomeoneIsWorking/mgba`, the libretro core "mGBA (built-in)" is read from today).
- A recipe can be replaced or added without an openSU release, and a broken one is swapped for a
  fixed one the same way.
- openSU's code keeps the parts every emulator shares: downloading with checks, the kept
  listings, installing beside the version in use, the launch, the pads.

## State

- Not built. Release sources are data in `assets/emulators.json`, but it ships inside openSU,
  so changing one takes a release: the mGBA libretro fork is pinned there to its `2026-11-10` tag,
  so a newer fork release is not seen. How an emulator is updated and its config writers (for
  example `library/yuzu_config.cpp`) are C++.
