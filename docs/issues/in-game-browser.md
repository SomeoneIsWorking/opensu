# A browser while playing, with shortcuts

Status: open, planned.

The player: like the Decky web browser plugin, "browser shortcuts when you wanna look something up
while playing ... we need a browser".

One browser for both (2026-12-05, Fedora, the player): "Not just in-game browser but browser for
things like GoG sign-in etc". It is Painted Wall's own browser of `docs/plans/store-sign-in.md` step 2
(the player, 2026-11-25: "openSU needs its own browser with an option to import cookies from other
browsers (Zen in this case) so we can use google login on GoG and Epic if the user wants"), on the
platform's engine, with Painted Wall's own profile and cookies imported on request. The earlier
decision here, an installed Chromium or Firefox in kiosk mode, is dropped: it cannot watch for a
store's redirect.

Decided:
- It runs as its own window on the stage, over a game while one runs, or on Home's stage when none
  does. Gamescope is told to show it in front (`GAMESCOPECTRL_BASELAYER_WINDOW`) while it is open;
  the game is in front again when it closes. The switcher takes it over when multitasking lands.
- Driven by the pad and touch, and typed into with the on-screen keyboard (`on-screen-keyboard.md`).
- Sign-ins (GOG, Epic's fallback, SteamGridDB) open their page in it and it finishes the sign-in on
  the store's redirect, with no `xdg-open` and no add-on.
- Shortcuts: a list in Settings (name, URL, optional `{game}` placeholder for the game in front),
  shown in the quick menu during play. Defaults: a web search, the game's wiki search, the game's
  page on its store.

Started 2026-12-05 (Fedora), the player: "Maybe we can work on the built in browser in the meantime".

Progress (2026-12-05, Fedora): `paintedwall-browser` (WebKitGTK 4.1) opens over a running game on
the stage through `/browser/open`, in front of it, and the game is in front again when it closes
(`/browser/close`); shown with a test game and example.com. Not built yet: the pad driving it,
sign-ins through it, the shortcuts list and its quick menu rows, cookies from another browser, a
browser opened from Home with no game running, and its bar's size on a 4K stage (the toolbar is
drawn at GTK's own scale, small there).
