---
id: 327
title: Minit (Epic) opens a GameMaker error box from an async HTTP event at start
status: open
created: 2026-12-16
updated: 2026-12-16
---

# Minit (Epic) opens a GameMaker error box from an async HTTP event at start

Seen 2026-12-16 on Fedora: Minit from Epic (`epic:Petrel`, installed with legendary, GE-Proton
11-19 in openSU's shared `wine-prefix`) starts, then shows a GameMaker error box instead of the
game: `ERROR in action number 1 of Async Event: HTTP for object oCameraInit: Data structure with
index does not exist. at gml_Object_oCameraInit_Other_62`, with Abort, Ignore, Copy and Clear.

Expected: Minit's title screen.

It shows with Minit running alone in an ordinary run (`scratch/p324a/minit-alone-60s.png`,
`minit-alone-90s.png`), the same box as beside Nuclear Throne, so it is not caused by the shared
Proton session (plan concurrent-games). Not traced: the HTTP request the event answers, and
whether the box also shows under a plain Proton or on Windows, are unknown.
