---
id: 135
title: The AppImage build re-clones every dependency from GitHub
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# The AppImage build re-clones every dependency from GitHub

Asked 2026-12-01 (fedora): why was GitHub being hit so hard?

`tools.package appimage build` keeps its own third-party prefix inside the container home
(`build/appimage/home/.local/share/opensu-thirdparty/`), apart from the shared prefix `build/agent`
uses. A new prefix key (a pin bump, such as the Gamescope fork pin in e28890cf) starts a new prefix
from nothing, so every `cmake/thirdparty/*.cmake` source is cloned again; four prefixes sit there
now (29 MB to 519 MB). No `ExternalProject_Add` sets `GIT_SHALLOW`, so each clone takes the
repository's whole history (the SDL fork alone resolves 156,952 deltas). Two runs that day failed
on the second clone (`SomeoneIsWorking/Granite`, then volk) with "could not read Username"; the repo
is public and an anonymous `git ls-remote` answered afterwards, so the cause of the 401 was not
established.

Wanted: a pin bump fetches only the source that changed, at its pinned commit, and the AppImage
build reuses sources already on this machine instead of fetching them from GitHub again.

## Fix

2026-12-01: `cmake/thirdparty/PinnedSource.cmake` fetches each pinned commit once, at depth 1 with
only the submodules it needs and, for Gamescope, its meson wraps, into the third-party root's
`sources/`, and every prefix build copies its source from there. The AppImage's container mounts the
host's root (`~/.local/share/paintedwall-thirdparty`) over its own, so its prefixes and sources
outlive `build/appimage` and share the host's. A pin bump now fetches only the dependency that moved.
