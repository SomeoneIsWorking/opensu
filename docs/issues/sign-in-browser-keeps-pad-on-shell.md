---
id: 366
title: The sign-in browser shows but the pad still drives openSU's menus
status: open
created: 2026-12-19
updated: 2026-12-19
---

# The sign-in browser shows but the pad still drives openSU's menus

Reported by the player (2026-12-19, Ally): with a browser open, the pad still went to openSU's UI
(its sounds played). The browser was GOG's and Epic's sign-in page, opened through `xdg-open`
(Ally log 10:43–10:44 UTC: `GOG: sign-in page opened`, `Epic: sign-in page opened`, then
`xdg-open did not finish in time; killing it`). openSU does not track that window as something in
front, so the shell keeps the pad.
