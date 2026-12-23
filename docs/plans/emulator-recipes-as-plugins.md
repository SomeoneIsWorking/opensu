---
id: 241
title: Emulator handling as swappable recipes
status: in-progress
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

## Release sources as a feed (phase 1)

Where each emulator's and core's releases are is a file of its own, `assets/emulator_sources.json`:
a revision and, by catalog id, the `"release"` the catalog had inline. The rest of the catalog
(`assets/emulators.json`) ships as before.

- **The feed is that same file on openSU's `main`**, read with its ETag at the start of each update
  check (once a day while openSU downloaded something, when the player asks, and after a download
  failed, since the project may have moved). No service of its own, and one home for the data: a
  release ships the newest file there is.
- **Signed.** The file says which programs are downloaded and run, and it is taken without asking,
  so HTTPS from GitHub is not enough: `emulator_sources.json.sig` is its Ed25519 signature, checked
  against the key compiled in (`library::roms::sourceKey`) when it is fetched and each time the kept
  copy is read. `tools.emulator_sources sign` signs after an edit; `emulator_sources_test` fails on
  a commit without it.
- **Never backwards.** Only a higher revision than the one in use is taken, so an old signed file
  served again changes nothing, and a newer openSU's shipped file wins over an older kept one.
- **What it can change** is only where the release of an emulator this openSU knows is, `null` for
  none, and a core's pins with it. A downloaded build is checked as before: the pinned SHA-256, the
  one its release publishes, and the project's own download address. Commands, folders and config
  writers stay in the release.
- A file this version cannot read (a later format, a malformed entry) leaves the shipped sources in
  use. A newer one is taken while nothing downloads, then the releases are checked again.
- Emulators, cores, Wine and Proton stay downloads; the feed carries addresses and pins alone.

## Later phases

2. A whole catalog entry through the same signed file: a new emulator, a changed command line, a
   core's options. Needs a rule for which fields an unattended change may touch, since these run a
   program with arguments.
3. The player's own recipes beside openSU's (`<data>/opensu/emulators/*.json`): another fork's
   core, with the consent Lua plugins ask for.
4. The config writers (`library/yuzu_config.cpp` and the others) as Lua plugins, where they take
   logic, once the plugin API can write an emulator's settings.

## State

Phase 1 is built (2026-12-23, Fedora). In hidden runs against a stand-in feed, revision 9 signed for another text was
refused and the shipped sources stayed in use; signed properly it was kept, put in use, and PCSX2's releases were asked
for at the address it moved them to; the next start used the kept file. The player's openSU reads the feed from `main`
once this is there.

The signing key is on the maintainer's machine (`tools/emulator_sources.py`), outside git. Without it the feed cannot
be changed; an openSU release with a new public key starts it again.

Not started: phases 2 to 4.
