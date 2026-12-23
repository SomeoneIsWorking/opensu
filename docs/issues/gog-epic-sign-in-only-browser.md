---
id: 365
title: Adding GOG or Epic only opens the browser; no copying a login from elsewhere
status: open
created: 2026-12-19
updated: 2026-12-23
---

# Adding GOG or Epic only opens the browser; no copying a login from elsewhere

Reported by the player (2026-12-19, Ally; asked before, not built): adding GOG or Epic should offer
to copy the login from a paired openSU (Fedora), and from what else on the machine holds one: the
GOG Galaxy install for GOG, the Epic Games Launcher or Legendary for Epic. Today the wizard only
opens the store's page in the browser. Steam's wizard already offers its own copies (this PC's
Steam login, Copy from <paired openSU>; plans/library-integrations.md).

The earlier request is in plans/integrations-and-android-as-plugins.md: a store's sign-in is one
of several ways, copying the login from a launcher already signed in (Epic Games Launcher,
Legendary, Heroic) or the browser, each asked before copying. This report adds a paired openSU
(Fedora) as a source for GOG and Epic, and GOG Galaxy for GOG; the work is built as that plan says.

## Cause and fix

`src/app/integration_wizard.cpp:IntegrationWizard::start` had one step for GOG and Epic, opening the
store's page. It now asks how to sign in when there is a sign-in to copy: the store's page, Heroic on
this machine, or a paired openSU, whose player is asked first (`/lan/login`, design/lan.md#store-sign-ins).
An Epic session Legendary keeps here already is openSU's own, so it is used with nothing asked.

## Left

- To show: on the Ally, with this build on it and on Fedora and Fedora signed in to GOG,
  `POST /library/add` with `set-up:gog`, then `POST /wizard/pick` with
  `wizard.login.copy:<Fedora's peer id>`; allow it on Fedora; Library on the Ally lists the GOG
  games. The same with `set-up:epic`. Then open a GOG page on both a day later: GOG's refresh token
  is the same on both, and whether GOG ends one side's when the other refreshes is not known.
- Copy from Heroic needs a Heroic signed in to a store; none was on the machines at hand.
- Not built: GOG Galaxy (Windows and macOS only, its token in Galaxy's own store) and the Epic Games
  Launcher (`legendary auth --import`, which asks on the terminal and reads a Windows install).

2026-12-23: the first step under Left needs the player, who allows the copy on Fedora's screen.
