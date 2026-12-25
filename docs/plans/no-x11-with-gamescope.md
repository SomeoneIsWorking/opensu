---
id: 218
title: Talk to Gamescope over Wayland, not X11
status: in-progress
created: 2026-12-04
---

# Talk to Gamescope over Wayland, not X11

Asked 2026-12-04 (Fedora desktop session), after the X crash
([x-io-error-exits-app](../issues/x-io-error-exits-app.md)): whether any part needs X11 at all; if only for Gamescope, that should change

## Why it is X11 now

Gamescope's control surface is X root properties on its Xwayland, so openSU keeps X
connections to the stage's display:

- `session::GamescopeWindows` (now on the fork's Wayland protocol, step 1): `GAMESCOPE_FOCUSABLE_WINDOWS`, `GAMESCOPE_FOCUSED_WINDOW` (whether a
  game shows a window, what has focus).
- `session::RootProperties` (night mode, frame generation, scaling, `GAMESCOPE_HIDE_STEAM_CLIENT`):
  writes on the root (now through the fork's Wayland protocol).
- `session::GameKeys` (gone): shortcuts over a game from XInput2 raw keys on the desktop's own display.

The pointer and keys go through libei (`session::EiInput`), not X.

## Plan

The Gamescope fork gets a private Wayland protocol (beside its `gamescope-control`) that carries
what the root properties carry: the focusable windows with pids and the focused one as events,
and the settings as requests. openSU talks it on the stage's `gamescope-0` socket.

1. The fork's protocol: focus and window list events, the property writes as requests; Xwayland
   and xdg windows alike, so no xdg-id special case.
   Done for the windows: the fork's `gamescope_windows` (5b921dd2) sends the focusable list and
   the focused window; `session::GamescopeWindows` reads it. `gamescope_root_properties`
   (e8515a40) sets a root property as an X client would, so steamcompmgr's handlers take it
   unchanged; `session::RootProperties` (night light, frame generation, scaling, Steam window
   hiding) writes through it.
2. openSU's session owners move to it one by one behind their current interfaces
   (`launch::GameWindows`, `display::FocusSource`, the setting writers), each shown on the stage.
3. Typing goes through libei's keyboard beside its pointer; XTest goes.
   Done: `session::EiInput` sends the keys, `session::StageKeymap` reads the key map from the
   stage's seat keyboard; game typing and remote play's keys use them, and `XTestInput` is gone.
4. Remote play's window size and cursor come from the protocol.
   Done: gamescope_windows v2 (53baf8bf) sends the focused window's size and whether the cursor
   has no visible pixel; `stream::GameWindow` reads them through `session::GamescopeWindows`.
5. Shortcuts over a game come from the pads and keyboards openSU already reads; XInput2 goes.
   Done: openSU's window keeps the keyboard over a stage game and forwards its keys, so `HostedGameOverlay` reads the
   shortcuts among them; `session::GameKeys` is gone.
   The titles in Guide › Windows come with the window list ([window-switching](window-switching.md)).
6. `session::XDisplay` is deleted with the last X owner; games keep
   Xwayland, openSU has no X connection of its own. Done.
