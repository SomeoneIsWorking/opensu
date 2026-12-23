---
id: 410
title: A TV remote gets a keyboard's prompts and cannot reach every action
status: resolved
symptom: on a TV the prompts read Esc, Enter, F and Y, and what those keys do cannot be done with a remote
state_items: []
tags: [ui, input, android, tv]
created: 2026-12-22
updated: 2026-12-23
---

# A TV remote gets a keyboard's prompts and cannot reach every action

Asked 2026-12-22, from what openSU 0.7.2-498 showed on the tablet with a remote's keys: a remote is to be an input
kind of its own with its own prompts, and every action of every page reachable with up, down, left, right, OK and Back.

## Cause

`ShellWindow::handle` took every key as a keyboard's and `ShellApp::handleKeyboard` noted a keyboard for it, so the
prompts named keys a remote has not, and nothing else led to their actions. Typing was closed to it as well: a remote
counted as a keyboard, for which no on-screen keyboard opens, and the default one is the wheel, which needs a stick.

## Fix

On a television (`SDL_IsTV`):

- `input::LastDevice` has the device `Remote`. OK, Menu and Back are a remote's; the arrows are too, unless a keyboard was
  typed on last.
- OK presses when let go and, held for half a second (`input::RemoteOk`), asks for more. A remote's Menu key does the
  same, and nothing needs it.
- Asked for more, a page lists the actions its prompts name that a remote has no key for (`app::RemoteActions`, from
  `gpu2d::ui::Navigator::unboundHints`), and OK on one does it. Home lists Search, Flat, Layout, Menu and the next and
  previous tab. A page needs nothing of its own for this, only a prompt for each of its actions.
- The prompts are OK, a back arrow, and "Hold for more" where there is more.
- The on-screen keyboard opens as the grid; OK held is capitals. On Controller mapping's lists it is the next tab.

`POST /input` with `remote` after the button shows it on any machine; `start remote` is the Menu key.

## Walked with a remote's own keys (2026-12-23)

The 32-bit build (0.7.2-551) on the tablet as a 1920 x 1080 television (`OPENSU_TELEVISION=1`), driven by a made-up
Bluetooth remote with a D-pad, OK, Back and Menu (`adb shell hid`): Home, Library, a console's folder, a game's page,
Settings, the Guide and Search drew and took the arrows, a short OK and Back; Back in the Guide left for the launcher
and openSU came back whole. Wrong there, and fixed since:

- **OK was a keyboard's Enter.** SDL gives Android's D-pad centre the scancode Return, which `ShellWindow::takeRemoteKey`
  took for a keyboard: every OK turned the prompts to Esc and Enter, OK held did nothing more, and Search opened no
  on-screen keyboard. `app::remoteKeyOf` reads the system's own code, which SDL leaves in the event.
- The dock named LB and RB, which a remote has not (`LastDevice::stepsTabs`); the tabs are in its list.
- The Guide's panel and a page's ground ended at the title-safe margin instead of the screen's edge (gpu2d's `bled`).

Walked again the same way with these fixed (0.7.2-579, 32-bit): the prompts stay OK and Back, OK held opens More on Home and
in a console's folder, Search from it opens the on-screen keyboard and a key pressed there searches, the dock names no buttons, and the
Guide's panel reaches the screen's edges.

Left:

- In the Guide on a television Back's prompt says Close, though Back there leaves openSU.
- The on-screen keyboard names R3 for its settings, which a remote has not.
- The dock and the on-screen keyboard reach into the bottom 5% that a television may cut off.

## Not reached with a remote

- A chord for a shortcut or a Guide menu chord is pressed on a controller; Back leaves the page that waits for one.
- An action that a page has without a prompt for it. None is known; each page is still to be walked with a remote.

## Check

On a television, with `OPENSU_TELEVISION=1` and a remote's keys, or with `/input ... remote`: Choose artwork's prompts are OK, Back and Hold for more, and holding OK
lists Match a different game and Connect SteamGridDB, each of which opens.

## What was left (2026-12-23)

All three are changed: Back's prompt in the Guide on a television says Leave when a remote is in
hand, the on-screen keyboard names no R3 for a remote, and the dock and the keyboard keep out of the
title-safe margin.

Left: those three seen in one run with `OPENSU_TELEVISION=1`.

## The clock beside the dock (2026-12-23)

A run with `OPENSU_TELEVISION=1` shows the three. It also showed the clock and date below the raised
dock: `Hud::drawClockBar` centred them on the dock's place without the margin. They stand with the
dock now.

## Shown (2026-12-23)

A run with `OPENSU_TELEVISION=1`: the clock and date stand with the raised dock, Home's prompts read
OK Details and OK Hold for more, and the Guide's read Leave and OK Select, all inside the title-safe
margin. Commits 04eccfce1 and the one that carries this.
