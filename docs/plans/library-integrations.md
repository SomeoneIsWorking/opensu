---
id: 94
title: Library as integrations
status: done
created: 2026-11-26
---

# Library as integrations

Status: built (2026-11-26); the 2026-11-27 Steam and Epic settings below built 2026-12-03: Settings
has no Steam page, Configure on Steam's tile opens it by itself (with Steam's install folder), and
Configure on Epic's or GOG's opens that store's page with its install folder. Asked again 2026-12-03 (Fedora): that removing Steam from Settings, with Steam's settings in its library context menu, had been asked before.

The player: the library view shows no games, only sub-libraries such as Steam and the consoles; its
add buttons go, leaving one Add at the end that opens a screen listing the integrations that can be
added; the integration settings menu goes too, and an added integration is configured, removed or
added to Home from the context menu Start opens on it (a library added to Home shows as a library). Adding one runs a wizard; for Steam:
fumarole or the Steam client, then for the client its mode with a line on each (in a login session
always openSU's own), then the login, normally or copied from another openSU on the LAN.

## What Library shows

- The sub-libraries only: each store or source in force (Steam, Epic, GOG, the player's own
  games, each paired openSU, Giveaways while a store shows) and each console with ROMs. No All
  games tile and no game tiles.
- The player's own games are two libraries, each shown while it has games: this OS's programs
  (AppImages, Flatpaks, binaries and scripts, native Lutris and Steam shortcuts), named by the
  host (Linux, macOS; Windows on Windows, where there is no second one), and Windows, the `.exe`s
  run under Wine (`own::nativeOwn` false). Store games stay in their stores, another openSU's in
  its tile. Each keeps Add a game, Configure (Library's game folders) and Add to Home under its own
  key (`launcher:own:native`, `launcher:own:windows`); a Home choice saved for the old single
  library holds for both.
- One Add tile, last.
- The order stays `launcherOrder`, then the LAN hosts, then Giveaways, then the consoles.

## Add

A press on Add opens a list page, "Add to library":

- Each integration this build offers and the player has not added (`integrationEntries`), with its
  note: Steam, Epic Games, GOG, Standalone emulators, Lua plugins, LAN.
- The things that add games rather than an integration: Add a game, Add a game folder, Add a ROM
  folder, Import from a PC on your network (while LAN is on).

Picking one starts its wizard; one with nothing to ask turns on and says so.

## Wizards

Each is a short run of pages over the list, Back stepping back a page; nothing is kept until the
last page.

- Steam: how openSU should get Steam games fumarole (installs and runs Steam games without the
  Steam client) or the Steam client. The client asks its mode, each with a line: Normal (your
  desktop Steam, left running), Managed (openSU's own Steam in its session, closed with it),
  Isolated (openSU's own Steam that sees only openSU's display and the controllers it is given).
  In a login session there is no choice: the session's default, Managed. The client asks for its
  own login when it starts. fumarole then signs in: a QR code the Steam mobile app scans
  (`fumarole auth --qr`, shown on its own page and refreshed as Steam changes it), this PC's Steam
  login (`--from-steam`), Copy from <name> for each paired, announced openSU; signing in
  adds Steam. A copy asks that openSU (`/lan/login`), whose player is asked as for a profile
  copy, waits on its own page (Back stops waiting), and pipes the sign-in that openSU's
  `fumarole auth --export` printed into `fumarole auth --import` here
  ([lan.md](../design/lan.md#store-sign-ins)).
- Epic and GOG: nothing when openSU already keeps the sign-in. Otherwise a page with the store's own
  page (`docs/plans/store-sign-in.md`), Copy from Heroic when Heroic here is signed in, and Copy
  from <name> for each paired, announced openSU; with nothing to copy from, the store's page opens
  at once.
- Emulators, plugins, LAN: nothing to ask; turned on.
- ROM folder, game, game folder, LAN import: the flows Library's add tiles start today.

## Start on a sub-library

The tile menu (Select or Start) on a Library
tile:

- Configure: the integration's own settings page (Steam's mode and controllers, Steam libraries;
  Epic and GOG accounts; a console's ROM folders and emulator).
- Remove: turns the integration off after a question, or forgets another openSU. Only offered
  where there is something to turn off. fumarole's games are listed only once Steam is added (as
  fumarole or the client). A console has none yet: ROM folders are not
  kept per console.
- Add to Home / Remove from Home: puts the sub-library on Home as a library tile, which opens it.

## Settings

There is no Settings › Integrations. Each integration's settings are on its own page and take
effect when picked: Steam's page leads with its mode and, for Isolated, what Steam sees, then the
client's libraries (through fumarole it has neither). Standalone emulators, Lua plugins and the LAN
have no Library tile of their own, so a Remove row heads their pages, asking first. Configure on a
tile opens the Steam page for Steam, Wine for Epic and GOG, LAN for another openSU, Library's game
folders for the player's own games, and the console's settings for a console.

## Order of work

1. Library shelf: no All games, one Add tile, the Add page listing what can be added.
2. Start's context menu on Library tiles: Configure, Remove, Add to Home; library tiles on Home.
3. Wizards: Steam (fumarole or client, mode, login), the rest turning on.
4. Settings › Integrations removed, its rows on the Configure pages.
5. Steam login copied over the LAN.

## Added means working

The player (2026-11-27, Ally, after Steam through fumarole showed "0 games" unsigned): an integration
should not count as added when it cannot work.

- A store that cannot list its games until the player acts (fumarole not signed in, Epic or GOG
  with no sign-in: `Availability::Attention`) has no Library tile, Giveaways do not count it, and
  it stays on the Add page, "Sign in to <store>", picking it running that store's sign-in.
- The Steam wizard has no "Sign in later": fumarole adds Steam only when its sign-in succeeds.

## Store settings live on the store's tile

The player (2026-11-27, Ally): Steam does not belong in the Settings window, its settings only in
Steam's context menu; Epic's context-menu settings lead to Wine instead, and should hide the option
or open an Epic page, which could hold its install paths (inheriting openSU's by default).

- Settings has no Steam page; Configure on Steam's tile is the only way to it.
- Configure on Epic's tile (and GOG's) opens that store's own page, not Wine. It holds the store's
  install folder, which follows openSU's own until the player picks one.
- The player (2026-11-27, Ally): the same for anything else of Epic's, such as its Wine version and
  prefix, which each game's settings can override too. Epic's
  and GOG's pages also hold their Wine runner and prefix, following openSU's Wine choice until the
  player picks one; each game's settings can override them again.
- The player (2026-11-27, Ally): everything goes through the layered config. Each of these
  (install folder, Wine runner, prefix) resolves through one layered lookup: the game's own choice,
  else its store's, else openSU's.
- The player (2026-11-27, Ally, on The Smurfs – Dreams – Cosmic Skin's settings, a Windows game from
  a games folder): a Windows game should show Wine settings there, and its breadcrumbs should say it
  is a Windows game. A Windows game's settings show
  its Wine runner and prefix (the game's layer over its library's and openSU's), and its trail
  names the Windows library it is in (Home › Windows › The Smurfs …).
