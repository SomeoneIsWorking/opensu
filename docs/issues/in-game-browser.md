# A browser while playing, with shortcuts

Status: open, planned.

The player: like the Decky web browser plugin, "browser shortcuts when you wanna look something up
while playing ... we need a browser".

Decided: Painted Wall opens web pages as one of its open things (`multitasking.md`), not an embedded
engine:
- Linux: an installed Chromium-based browser or Firefox in app/kiosk mode, with a Painted Wall profile
  of its own under `<data>/paintedwall/browser`, started inside Painted Wall's Gamescope, so it sits in the
  switcher beside the game and the game stays paused or muted behind it. Missing browser: a refusal
  naming the install command per distribution.
- Other platforms: the system's default browser.
- Shortcuts: a list in Settings (name, URL, optional `{game}` placeholder for the game in front),
  shown in the quick menu during play. Defaults: a web search, the game's wiki search, the game's
  page on its store.
- The on-screen keyboard (`on-screen-keyboard.md`) types into it.

Started 2026-12-05 (Fedora), the player: "Maybe we can work on the built in browser in the meantime".
Multitasking's switcher is not built yet, so the browser comes first as its own window on the stage:
Gamescope is told to show it in front (`GAMESCOPECTRL_BASELAYER_WINDOW`) while it is open, and the
game is in front again when it closes. The switcher takes it over when multitasking lands.
