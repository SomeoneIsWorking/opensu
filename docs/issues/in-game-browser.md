---
id: 29
title: A browser while playing, with shortcuts
status: open
created: 2026-10-22
updated: 2026-12-23
---

# A browser while playing, with shortcuts

The player: like the Decky web browser plugin, browser shortcuts to look something up while playing; a browser is needed.

One browser for both (2026-12-05, Fedora, the player): not only an in-game browser, but one for
things such as GOG's sign-in too. It is openSU's own browser of `docs/plans/store-sign-in.md` step 2
(the player, 2026-11-25: openSU needs its own browser that can import cookies from another browser,
Zen here, so a Google login works on GOG and Epic when the player wants it), on the
platform's engine, with openSU's own profile and cookies imported on request. The earlier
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

Started 2026-12-05 (Fedora), the player: the built-in browser could be worked on meanwhile.

Progress (2026-12-05, Fedora): `opensu-browser` (WebKitGTK 4.1) opens over a running game on
the stage through `/browser/open`, in front of it, and the game is in front again when it closes
(`/browser/close`); shown with a test game and example.com. Not built yet: the pad driving it,
sign-ins through it, the shortcuts list and its quick menu rows, cookies from another browser, a
browser opened from Home with no game running, and its bar's size on a 4K stage (the toolbar is
drawn at GTK's own scale, small there).

Progress (2026-12-15, Fedora): the pad drives it as a mouse with a few keys (`app::BrowserPad`,
plan 285), with openSU drawing an arrow where it points; Start closes it. It opens from Home with
no game running (Choose artwork's Search the web), the stage's picture then in front of the shell.
Shown by pad on a nested stage. GOG's and Epic's
sign-ins open in it since 2026-12-22 (plan 91). The bar and the pages are sized to the screen since
2026-12-22 (`screenScale`, an 800 pixel tall screen being 1): GOG's sign-in was a tenth of a 4K stage wide.

Progress (2026-12-23, Fedora, a hidden run with a test game):
- Shortcuts (`app::BrowserShortcuts`): Settings › Browser lists them, adds, renames, points and removes them, and
  restores the first ones (a web search, the game's wiki, its store page). `{game}` stands for the
  name of the game in front, `{store}` for its store page. Quick settings' Game tab shows them under Browser while a
  game is in front; one whose address needs something the game lacks is left out. Picking one closed Quick settings
  and opened the page with the game's name filled in, and the game was in front again once the browser closed.
- A hold opens the page's own menu on every page, on the lift, without following the link (`BrowserWindow::onLongPress`);
  shown with a held left button, which the same GTK gesture takes. Its entries are spaced for a finger.
- A link that asks for a new window opens in the one there is; before, it did nothing.
- The Guide menu's Keyboard types into a page's field.

Cookies from another browser are step 3 of `docs/plans/store-sign-in.md`, not of this issue.

Left to check, on the Ally or another touchscreen: hold a finger on a link in the browser and lift it; the link's menu
should open and stay.
