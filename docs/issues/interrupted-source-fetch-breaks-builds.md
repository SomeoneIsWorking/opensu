---
id: 496
title: A build stopped while it fetches a pinned source breaks every later build
status: open
symptom: Unable to find current revision in submodule path, from PinnedSource.cmake, on every build after one was stopped
state_items: []
tags: [build, tooling]
created: 2026-12-23
updated: 2026-12-23
---

Seen on 2026-12-23: a round was stopped while Gamescope's submodules were fetched, and the next one failed on the
half-made `subprojects/openvr`. Removing that entry of `~/.local/share/opensu-thirdparty/sources` got the build going.

## Cause

`cmake/thirdparty/PinnedSource.cmake` `opensu_pinned_source` moves the commit into place before its submodules are
fetched, so a stop in between leaves an entry that looks whole.

## Fix to make

Fetch the submodules in the `.partial` entry, before the rename. The file is part of every component's digest, so the
change rebuilds them all: it goes in with the next change that does so anyway.
