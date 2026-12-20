---
id: 380
title: The library opened over a remote play stream does not answer the pad
status: open
created: 2026-12-20
---

# The library opened over a remote play stream does not answer the pad

Reported 2026-12-20 on the Ally while streaming Elden Ring from the Fedora host: after going to the
library from openSU over the stream, the pad does not move through it. The Ally's `/state` then
reads `libraryOverGame: true`, `remotePlay: playing`, `inputDevice: pad`.
