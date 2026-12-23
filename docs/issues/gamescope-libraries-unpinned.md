---
id: 407
title: Gamescope's own libraries are not pinned and are downloaded again for every Gamescope commit
status: resolved
symptom: a build after a Gamescope pin bump fails with "subprojects download failed" while gitlab.freedesktop.org is down
state_items: []
tags: [build, gamescope, dependencies]
created: 2026-12-22
updated: 2026-12-23
---

# Gamescope's own libraries are not pinned

Found on the Ally, 2026-12-22: the build of `12d940e29` stopped at libdrm and wayland, whose server
answered 503 and then not at all.

Cause: the wraps in the Gamescope fork's `subprojects/` (libdrm and wayland among them) say
`revision = HEAD`, and `cmake/thirdparty/PinnedSource.cmake` keeps one source entry per Gamescope
commit. Each new commit clones the libraries again, whole, and may build other versions of them than
the last one or another machine did.

Fix to make, with the next Gamescope pin bump since it rebuilds every third-party prefix: name a
commit in each wrap of the fork, and have `opensu_pinned_source` take a subproject whose wrap is the
same from another entry of the cache before it downloads.

The Ally's cache was filled with the two sources from its previous Gamescope entry by hand.

2026-12-23: the fork names a commit in a wrap of its own for each library wlroots wraps (3b25cea4), at the
versions the last build used, and clones each at depth 1: 28 MB where the clones took about 800.
`opensu_pinned_source` takes a subproject another commit's entry holds for the same pinned wrap
(`opensu_take_subprojects`). Pinned at 852d21e2, the fork's `opensu`.

Shown 2026-12-23 (Fedora): the first build in the shared build image cloned the pinned commits, the next, of a new
Gamescope commit, found every wrapped library already there, and that Gamescope runs. The submodules (openvr,
150 MB) still come down again for every commit.
