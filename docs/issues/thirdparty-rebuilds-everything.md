---
id: 141
title: One dependency's change rebuilds every dependency
status: resolved
created: 2026-12-01
updated: 2026-12-02
---

# One dependency's change rebuilds every dependency

Asked by the player (2026-12-01, Fedora): why are dependencies rebuilt every time?

Seen the same day: adding libei-devel to the build image, then bumping the Gamescope fork's pin,
each rebuilt the whole prefix (PyroWave with Granite, librashader, SDL, libzt, Gamescope, the
D-Bus proxy, frame generation), about an hour each, when only Gamescope's inputs had changed.

Cause: `tools/check/thirdparty.py` `identity` names one prefix for everything, from a digest over
all of `cmake/thirdparty`, every pin in `cmake/ThirdParty.cmake`, the toolchains and the build
image, so any one of those changing makes a new prefix built from nothing.

Fix: each dependency is its own prefix, keyed only by its own CMake file, its own pin, the
toolchain and the image (and the prefixes it builds against: Gamescope's on the frame generation
library), and a Painted Wall tree's `CMAKE_PREFIX_PATH` lists them. A pin bump then rebuilds that
dependency and what builds on it. A build image change still rebuilds everything built in it,
which is correct: the system libraries they link changed.
