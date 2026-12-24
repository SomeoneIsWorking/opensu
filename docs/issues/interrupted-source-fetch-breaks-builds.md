---
id: 496
title: A build stopped while it fetches a pinned source breaks every later build
status: resolved
symptom: Unable to find current revision in submodule path, from PinnedSource.cmake, on every build after one was stopped
state_items: []
tags: [build, tooling]
created: 2026-12-23
updated: 2026-12-24
---

Seen on 2026-12-23: a round was stopped while Gamescope's submodules were fetched, and the next one failed on the
half-made `subprojects/openvr`. Removing that entry of `~/.local/share/opensu-thirdparty/sources` got the build going.

## Cause

`cmake/thirdparty/PinnedSource.cmake` `opensu_pinned_source` moved the commit into place before its submodules were
fetched, so a stop in between left an entry that looked whole.

## Fix

The commit, its submodules and its meson subprojects are all fetched in the `.partial` entry, which is then renamed.

The Gamescope, GamescopeProtocols and FrameGen components share one entry, as they pin the same commit, and name all,
none and two of its submodules. An entry therefore says what it holds in `.git/opensu-fetched`; a component that needs
more has it fetched anew and swapped in. An entry from before this has no such record and is fetched once more by a
component that needs submodules.

Checked by `tools/check/tests/test_pinned_source.py`: a build killed between two submodules leaves no entry and the next
one fetches it whole; components sharing a commit each get the submodules they name. A real fetch of the Gamescope
fork into a scratch store, killed while `openvr` was fetched, left only the `.partial` entry; the next one was whole, all
21 submodules, and the two components that share the entry took it as it was.
