# A browser while playing, with shortcuts

Status: open, planned.

The player: like the Decky web browser plugin, "[quote removed]"
.

One browser for both (2026-12-05, Fedora, the player): "[quote removed]"
. It is Painted Wall's own browser of `docs/plans/store-sign-in.md` step 2
(the player, 2026-11-25: "[quote removed]"
), on the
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

Started 2026-12-05 (Fedora), the player: "[quote removed]".
