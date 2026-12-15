---
id: 303
title: A third-party prefix build fails copying a pinned source while git repacks it
status: resolved
symptom: FrameGen's configure failed with "file COPY cannot set modification time on …/.git/modules/…/objects/pack/pack-….pack: No such file or directory"
state_items: []
tags: [build, thirdparty]
created: 2026-12-15
updated: 2026-12-15
---

# A third-party prefix build fails copying a pinned source while git repacks it

Found 2026-12-15 by the opensu-os agent building in its image container.

Cause: `cmake/thirdparty/PinnedSource.cmake` `opensu_pinned_source` copies the cached tree, `.git`
included, right after `git submodule update --depth 1`, whose detached auto gc may still be
repacking the submodule's objects.

Fix: every git that `opensu_git` runs has `-c gc.auto=0`, which reaches the submodules' git too
(checked with `git -c gc.auto=0 submodule foreach 'git config gc.auto'`), so nothing repacks
behind the copy. The prefixes were rebuilt with it (`tools.check deps`, every component).
