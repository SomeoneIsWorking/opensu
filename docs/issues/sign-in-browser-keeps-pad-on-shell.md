---
id: 366
title: The sign-in browser shows but the pad still drives openSU's menus
status: resolved
created: 2026-12-19
updated: 2026-12-25
---

# The sign-in browser shows but the pad still drives openSU's menus

Reported by the player (2026-12-19, Ally): with a browser open, the pad still went to openSU's UI
(its sounds played). The browser was GOG's and Epic's sign-in page, opened through `xdg-open`
(Ally log 10:43–10:44 UTC: `GOG: sign-in page opened`, `Epic: sign-in page opened`, then
`xdg-open did not finish in time; killing it`). openSU does not track that window as something in
front, so the shell keeps the pad.

Cause: `ShellApp::startSignIn` opened the page outside the stage (`StoreSignIn::open`), though
openSU's own browser (`WebBrowser`) takes the pad while it is in front.

Fix: on the stage, the sign-in opens in openSU's browser, which the pad drives as a mouse; it ends on
the store's page with the code and openSU finishes the sign-in ([plan 91](../plans/store-sign-in.md),
step 2). A stage whose browser cannot start says why instead of opening another one.

Shown on Fedora on 2026-12-22 (0.7.2-494): `/signin/gog/start` answers `"browser": true` with GOG's page
in front, and `/browser/close` goes back.

Left to show, on the Ally with this build, with GOG or Epic added and signed out:

1. `POST /signin/gog/start` answers `"browser": true`; `GET /state` and `/frame.png` show GOG's page
   in front, and `/input down` moves nothing in openSU's menus. `/browser/close` goes back.
2. The same with `/signin/epic/start`.
3. The player signs in to each once by hand: the browser closes itself, and the toast says GOG signed
   in, or Epic's code given to legendary.

2026-12-25: closed. In a hidden run with a home of its own, both stores' pages opened in openSU's browser in front, the pad's
directions moved nothing in the menus behind, and `/browser/close` went back. The sign-in by hand is
[plan 91](../plans/store-sign-in.md)'s.
