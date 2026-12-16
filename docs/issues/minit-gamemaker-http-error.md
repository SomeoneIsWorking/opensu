---
id: 327
title: Minit (Epic) opens a GameMaker error box from an async HTTP event at start
status: wontfix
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
Proton session (plan concurrent-games).

## Traced (2026-12-16, Fedora): the game's own camera server is gone

`oCameraInit` is Minit's GIF camera. At start it sends `http_get` to
`https://minit.camera/cameraEnabled.php` (and `requestUrl.php` for its API key; the strings sit
together in `data.win`: `cameraEnabled.php`, `cameraEnabledRequest`, `result`, `resultJson`,
`resultJsonMap`, `success`). Its HTTP async event decodes the reply with `json_decode` and reads
`success` from the map without checking it. Both endpoints now answer `308` to
`www.minit.camera`, which redirects to `https://minitgame.com/`, the game's HTML home page
(checked with `curl` from the host). `json_decode` of HTML gives -1, and reading a key from map -1
is GameMaker's "Data structure with index does not exist".

So the handler fails on the reply the server gives today, not on anything Wine or the container
changes: a runner that follows redirects (Windows' does) reaches the same HTML page, and no reply
at all is not JSON either. Not run on Windows; no public report of the box was found. Nothing in
openSU owns it. Blocking the host or answering with fake JSON for this one game would be a per-game
workaround, so none is built. Whether Ignore continues into the game was not tried.
